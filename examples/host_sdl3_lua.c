// ============================================================================
// examples/host_sdl3_lua.c — SDL3 host for BGI + Lua game script (C11)
// ----------------------------------------------------------------------------
// Usage:
//   cc build.c -o nob
//   ./nob run <path/to/script.lua>
//
// Lua contract:
//   Game.boot()
//   Game.tick(dtMs)
//   Game.signal(sig, a, b, data)
//
// This host binds a runtime API into Lua as global `RT.*`.
// ============================================================================

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

#include "core/joystick.h"
#include "core/control.h"
#include "dependencies/sdl3/bgi_sdl3.h"
#include "dependencies/lua/bgi_lua.h"
#include "bgi_runtime.h"

// ----------------------------------------------------------------------------
// Fixed tick clock
// ----------------------------------------------------------------------------

typedef struct TickClock {
  uint32_t tick_ms;
  uint32_t acc_ms;
  uint32_t max_catchup_ms;
} TickClock;

static void tickclock_init(TickClock* c, uint32_t tick_ms) {
  c->tick_ms = (tick_ms == 0) ? 16u : tick_ms;
  c->acc_ms = 0;
  c->max_catchup_ms = 250u;
}

static void tickclock_push_dt(TickClock* c, uint32_t dt_ms) {
  if (dt_ms > c->max_catchup_ms) dt_ms = c->max_catchup_ms;
  c->acc_ms += dt_ms;
}

static bool tickclock_can_step(const TickClock* c) {
  return c->acc_ms >= c->tick_ms;
}

static void tickclock_consume(TickClock* c) {
  c->acc_ms -= c->tick_ms;
}

// ----------------------------------------------------------------------------
// Translate semantic control -> runtime-neutral input
// ----------------------------------------------------------------------------

static BgiRuntimeInput translate_input(const BgiControl* ctl) {
  BgiRuntimeInput out;
  memset(&out, 0, sizeof(out));
  if (!ctl) return out;

  out.left  = (ctl->down[BGI_ACT_LEFT]  != 0);
  out.right = (ctl->down[BGI_ACT_RIGHT] != 0);
  out.up    = (ctl->down[BGI_ACT_UP]    != 0);
  out.down  = (ctl->down[BGI_ACT_DOWN]  != 0);

  out.action = (ctl->pressed[BGI_ACT_ACCEPT] != 0);
  out.cancel = (ctl->pressed[BGI_ACT_CANCEL] != 0);

  out.quit = (ctl->quit_requested != 0);
  return out;
}

// ----------------------------------------------------------------------------
// Lua signal bridging (semantic)
// ----------------------------------------------------------------------------

enum {
  LUA_SIG_CLICK  = 1,
  LUA_SIG_ACTION = 2,
  LUA_SIG_TEXT   = 4
};

static void lua_send_actions(BgiLua* lua, const BgiControl* ctl) {
  if (!lua || !ctl) return;

  for (int a = 0; a < (int)BGI_ACT_COUNT; ++a) {
    if (ctl->pressed[a]) {
      (void)bgi_lua_call_signal(lua, LUA_SIG_ACTION, a, 1, (int)ctl->mods);
    }
    if (ctl->released[a]) {
      (void)bgi_lua_call_signal(lua, LUA_SIG_ACTION, a, 0, (int)ctl->mods);
    }
  }
}

static void lua_send_clicks(BgiLua* lua, const BgiControl* ctl) {
  if (!lua || !ctl) return;

  if (ctl->pressed[BGI_ACT_CLICK_LEFT]) {
    (void)bgi_lua_call_signal(lua, LUA_SIG_CLICK, (int)ctl->mouse_x, (int)ctl->mouse_y, 0);
  }
  if (ctl->pressed[BGI_ACT_CLICK_RIGHT]) {
    (void)bgi_lua_call_signal(lua, LUA_SIG_CLICK, (int)ctl->mouse_x, (int)ctl->mouse_y, 2);
  }
}

int main(int argc, char** argv) {
  const char* script_path = NULL;
  if (argc >= 2) {
    script_path = argv[1];
  } else {
    fprintf(stderr, "Usage: %s <path/to/game.lua>\n", argv[0]);
    fprintf(stderr, "Example: %s examples/scripts/ego_example.lua\n", argv[0]);
    return 2;
  }

  const int FB_W = 320;
  const int FB_H = 200;
  const uint32_t TICK_MS = 16u; // ~60Hz

  // Backend init
  BgiSDL3 plat;
  BgiInput in;
  memset(&plat, 0, sizeof(plat));
  memset(&in, 0, sizeof(in));

  if (!bgi_sdl3_init(&plat, "BGI Runtime Host", FB_W, FB_H)) {
    fprintf(stderr, "[ERROR] bgi_sdl3_init failed\n");
    return 1;
  }

  // Runtime init
  BgiRuntime rt;
  BgiRuntimeConfig cfg;
  memset(&rt, 0, sizeof(rt));
  memset(&cfg, 0, sizeof(cfg));
  cfg.fb_w = FB_W;
  cfg.fb_h = FB_H;

  if (!bgi_runtime_init(&rt, &cfg)) {
    fprintf(stderr, "[ERROR] bgi_runtime_init failed\n");
    bgi_sdl3_shutdown(&plat);
    return 1;
  }

  // Lua init + load script
  BgiLua lua;
  memset(&lua, 0, sizeof(lua));

  if (!bgi_lua_init(&lua)) {
    fprintf(stderr, "[ERROR] bgi_lua_init failed\n");
    bgi_runtime_shutdown(&rt);
    bgi_sdl3_shutdown(&plat);
    return 1;
  }

  if (!bgi_lua_load_game(&lua, script_path)) {
    fprintf(stderr, "[ERROR] bgi_lua_load_game failed: %s\n", script_path);
    bgi_lua_shutdown(&lua);
    bgi_runtime_shutdown(&rt);
    bgi_sdl3_shutdown(&plat);
    return 1;
  }

  // Expose RT.* to Lua
  if (!bgi_lua_bind_runtime(&lua, &rt)) {
    fprintf(stderr, "[ERROR] bgi_lua_bind_runtime failed\n");
    bgi_lua_shutdown(&lua);
    bgi_runtime_shutdown(&rt);
    bgi_sdl3_shutdown(&plat);
    return 1;
  }

  if (!bgi_lua_call_boot(&lua)) {
    fprintf(stderr, "[ERROR] Game.boot failed\n");
    bgi_lua_shutdown(&lua);
    bgi_runtime_shutdown(&rt);
    bgi_sdl3_shutdown(&plat);
    return 1;
  }

  // CPU framebuffer (ARGB8888)
  uint32_t fb[FB_W * FB_H];

  TickClock clock;
  tickclock_init(&clock, TICK_MS);

  // CONTROL layer (semantic actions)
  BgiControlMap cmap;
  BgiControl ctl;
  memset(&cmap, 0, sizeof(cmap));
  memset(&ctl, 0, sizeof(ctl));
  bgi_control_map_default_basement(&cmap);

  bool running = true;
  while (running) {
    bgi_sdl3_poll(&plat, &in);
    bgi_control_update(&ctl, &cmap, &in);

    const uint32_t dt_ms = bgi_sdl3_dt_ms(&plat);
    tickclock_push_dt(&clock, dt_ms);

    lua_send_actions(&lua, &ctl);
    lua_send_clicks(&lua, &ctl);

    while (tickclock_can_step(&clock) && running) {
      tickclock_consume(&clock);

      const BgiRuntimeInput rin = translate_input(&ctl);
      if (!bgi_runtime_step(&rt, &rin)) {
        running = false;
        break;
      }

      (void)bgi_lua_call_tick(&lua, (int)clock.tick_ms);
    }

    bgi_runtime_render(&rt, fb, FB_W, FB_H);
    bgi_sdl3_present(&plat, fb);

    if (ctl.quit_requested) running = false;
  }

  bgi_lua_shutdown(&lua);
  bgi_runtime_shutdown(&rt);
  bgi_sdl3_shutdown(&plat);
  return 0;
}
