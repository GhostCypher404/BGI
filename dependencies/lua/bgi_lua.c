// ============================================================================
// dependencies/lua/bgi_lua.c — Minimal Lua host for BangDev BGI (C11)
// ----------------------------------------------------------------------------
// Calls Lua as plain functions:
//   Game.boot()
//   Game.tick(dtMs)
//   Game.signal(sig, a, b, data)
//
// Optional: expose a small runtime API to Lua as a global `RT` table.
// ============================================================================

#include "bgi_lua.h"

#include <stdio.h>
#include <string.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"

// Runtime API (from core/)
#include "bgi_runtime.h"

static bool lua_report_error(lua_State* L, const char* where) {
  const char* msg = lua_tostring(L, -1);
  if (!msg) msg = "(unknown lua error)";
  fprintf(stderr, "[LUA][ERROR] %s: %s\n", where ? where : "(?)", msg);
  lua_pop(L, 1);
  return false;
}

// ---------------------------------------------------------------------------
// RT binding helpers
// ---------------------------------------------------------------------------

static BgiRuntime* lua_get_rt(lua_State* L) {
  // RT functions are closures with rt pointer in upvalue #1
  return (BgiRuntime*)lua_touserdata(L, lua_upvalueindex(1));
}

static int l_rt_spawn(lua_State* L) {
  BgiRuntime* rt = lua_get_rt(L);
  if (!rt) { lua_pushboolean(L, 0); return 1; }

  // Args: (id, x, y, w, h, pri [, control [, col]])
  const int id  = (int)luaL_checkinteger(L, 1);
  const int x   = (int)luaL_checkinteger(L, 2);
  const int y   = (int)luaL_checkinteger(L, 3);
  const int w   = (int)luaL_checkinteger(L, 4);
  const int h   = (int)luaL_checkinteger(L, 5);
  const int pri = (int)luaL_checkinteger(L, 6);

  // Default control MUST include UPDATE so the object participates in blits.
  const int control = (int)luaL_optinteger(L, 7, (int)BGI_OBJ_UPDATE);
  const int col     = (int)luaL_optinteger(L, 8, 15);

  if (id < 0 || id >= BGI_RT_MAX_OBJS) {
    lua_pushboolean(L, 0);
    return 1;
  }

  BgiRtObj* o = bgi_runtime_spawn_obj(rt, (uint8_t)id, x, y, w, h,
                                     (uint8_t)pri, (uint16_t)control, (uint8_t)col);
  lua_pushboolean(L, o != NULL);
  return 1;
}

static int l_rt_kill(lua_State* L) {
  BgiRuntime* rt = lua_get_rt(L);
  if (!rt) return 0;
  const int id = (int)luaL_checkinteger(L, 1);
  if (id < 0 || id >= BGI_RT_MAX_OBJS) return 0;
  bgi_runtime_kill_obj(rt, (uint8_t)id);
  return 0;
}

static int l_rt_get_pos(lua_State* L) {
  BgiRuntime* rt = lua_get_rt(L);
  if (!rt) return 0;
  const int id = (int)luaL_checkinteger(L, 1);
  if (id < 0 || id >= BGI_RT_MAX_OBJS) return 0;

  BgiRtObj* o = bgi_runtime_get_obj(rt, (uint8_t)id);
  if (!o) return 0;

  lua_pushinteger(L, (int)o->o.x);
  lua_pushinteger(L, (int)o->o.y);
  return 2;
}

static int l_rt_set_pos(lua_State* L) {
  BgiRuntime* rt = lua_get_rt(L);
  if (!rt) { lua_pushboolean(L, 0); return 1; }

  const int id = (int)luaL_checkinteger(L, 1);
  const int x  = (int)luaL_checkinteger(L, 2);
  const int y  = (int)luaL_checkinteger(L, 3);

  if (id < 0 || id >= BGI_RT_MAX_OBJS) { lua_pushboolean(L, 0); return 1; }

  BgiRtObj* o = bgi_runtime_get_obj(rt, (uint8_t)id);
  if (!o) { lua_pushboolean(L, 0); return 1; }

  // Update prev for correct dirty-rect union in classic pipelines.
  o->o.prev_x = o->o.x;
  o->o.prev_y = o->o.y;
  o->o.prev_cel_w = o->o.cel_w;
  o->o.prev_cel_h = o->o.cel_h;

  o->o.x = (uint8_t)x;
  o->o.y = (uint8_t)y;

  lua_pushboolean(L, 1);
  return 1;
}

static int l_rt_set_var(lua_State* L) {
  BgiRuntime* rt = lua_get_rt(L);
  if (!rt) return 0;
  const int idx = (int)luaL_checkinteger(L, 1);
  const int val = (int)luaL_checkinteger(L, 2);
  if (idx < 0 || idx > 255) return 0;
  bgi_var_set(rt->var, (uint8_t)idx, (uint8_t)val);
  return 0;
}

static int l_rt_get_var(lua_State* L) {
  BgiRuntime* rt = lua_get_rt(L);
  if (!rt) return 0;
  const int idx = (int)luaL_checkinteger(L, 1);
  if (idx < 0 || idx > 255) return 0;
  lua_pushinteger(L, (int)bgi_var_get(rt->var, (uint8_t)idx));
  return 1;
}

static int l_rt_set_flag(lua_State* L) {
  BgiRuntime* rt = lua_get_rt(L);
  if (!rt) return 0;
  const int idx = (int)luaL_checkinteger(L, 1);
  const int on  = lua_toboolean(L, 2) ? 1 : 0;
  if (idx < 0 || idx > 255) return 0;
  bgi_flag_set(rt->flag, (uint8_t)idx, (uint8_t)on);
  return 0;
}

static int l_rt_get_flag(lua_State* L) {
  BgiRuntime* rt = lua_get_rt(L);
  if (!rt) return 0;
  const int idx = (int)luaL_checkinteger(L, 1);
  if (idx < 0 || idx > 255) return 0;
  lua_pushboolean(L, bgi_flag_get(rt->flag, (uint8_t)idx) ? 1 : 0);
  return 1;
}

bool bgi_lua_bind_runtime(BgiLua* lua, void* runtime_ptr) {
  if (!lua || !lua->L || !runtime_ptr) return false;

  lua_State* L = lua->L;
  BgiRuntime* rt = (BgiRuntime*)runtime_ptr;

  // Create global table RT
  lua_newtable(L); // [..., RT]

  // Helper macro: push closure with rt as upvalue
  #define RT_FN(name, fn)            \
    lua_pushlightuserdata(L, rt);    \
    lua_pushcclosure(L, (fn), 1);    \
    lua_setfield(L, -2, (name))

  RT_FN("spawn",    l_rt_spawn);
  RT_FN("kill",     l_rt_kill);
  RT_FN("get_pos",  l_rt_get_pos);
  RT_FN("set_pos",  l_rt_set_pos);
  RT_FN("set_var",  l_rt_set_var);
  RT_FN("get_var",  l_rt_get_var);
  RT_FN("set_flag", l_rt_set_flag);
  RT_FN("get_flag", l_rt_get_flag);

  #undef RT_FN

  lua_setglobal(L, "RT"); // pops table
  return true;
}

// ---------------------------------------------------------------------------
// Core host
// ---------------------------------------------------------------------------

bool bgi_lua_init(BgiLua* lua) {
  if (!lua) return false;
  memset(lua, 0, sizeof(*lua));

  lua->L = luaL_newstate();
  if (!lua->L) {
    fprintf(stderr, "[LUA][ERROR] luaL_newstate failed\n");
    return false;
  }

  luaL_openlibs(lua->L);
  lua->game_ref = LUA_NOREF;
  return true;
}

void bgi_lua_shutdown(BgiLua* lua) {
  if (!lua) return;

  if (lua->L) {
    if (lua->game_ref != LUA_NOREF) {
      luaL_unref(lua->L, LUA_REGISTRYINDEX, lua->game_ref);
      lua->game_ref = LUA_NOREF;
    }
    lua_close(lua->L);
    lua->L = NULL;
  }
}

static bool lua_store_game_table(BgiLua* lua) {
  lua_State* L = lua->L;
  if (!L) return false;

  // Stack top should have the Game table.
  if (!lua_istable(L, -1)) {
    fprintf(stderr, "[LUA][ERROR] Expected `Game` table (got %s)\n", luaL_typename(L, -1));
    lua_pop(L, 1);
    return false;
  }

  if (lua->game_ref != LUA_NOREF) {
    luaL_unref(L, LUA_REGISTRYINDEX, lua->game_ref);
    lua->game_ref = LUA_NOREF;
  }

  lua->game_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  return true;
}

bool bgi_lua_load_game(BgiLua* lua, const char* script_path) {
  if (!lua || !lua->L || !script_path || !*script_path) return false;

  lua_State* L = lua->L;

  // Load and run file. The script may:
  //  - return Game table, OR
  //  - define global `Game` and return nothing.
  if (luaL_loadfile(L, script_path) != LUA_OK) {
    return lua_report_error(L, "luaL_loadfile");
  }
  if (lua_pcall(L, 0, 1, 0) != LUA_OK) {
    return lua_report_error(L, "lua_pcall (run script)");
  }

  // If it returned something, prefer that.
  if (lua_istable(L, -1)) {
    return lua_store_game_table(lua);
  }

  // Otherwise pop return value and try global `Game`.
  lua_pop(L, 1);
  lua_getglobal(L, "Game");
  if (!lua_istable(L, -1)) {
    fprintf(stderr, "[LUA][ERROR] Script did not return a table and global `Game` was not found.\n");
    lua_pop(L, 1);
    return false;
  }

  return lua_store_game_table(lua);
}

// Pushes a callable function Game[method_name] on the stack.
// Contract: calls are plain functions (no implicit self).
// After this call, stack top is the function.
static bool lua_push_game_method(BgiLua* lua, const char* method_name) {
  lua_State* L = lua->L;
  if (!L) return false;
  if (lua->game_ref == LUA_NOREF) return false;

  // Push Game table
  lua_rawgeti(L, LUA_REGISTRYINDEX, lua->game_ref);   // [..., Game]

  // Push method: Game[method_name]
  lua_getfield(L, -1, method_name);                   // [..., Game, func?]

  if (!lua_isfunction(L, -1)) {
    fprintf(stderr, "[LUA][ERROR] Game.%s is not a function\n", method_name);
    lua_pop(L, 2); // pop func? + Game
    return false;
  }

  // Remove Game table, keep only function on top
  lua_remove(L, -2);                                  // [..., func]
  return true;
}

bool bgi_lua_call_boot(BgiLua* lua) {
  if (!lua || !lua->L) return false;
  lua_State* L = lua->L;

  if (!lua_push_game_method(lua, "boot")) return false;

  // Call: Game.boot()
  if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
    return lua_report_error(L, "Game.boot");
  }
  return true;
}

bool bgi_lua_call_tick(BgiLua* lua, int dt_ms) {
  if (!lua || !lua->L) return false;
  lua_State* L = lua->L;

  if (!lua_push_game_method(lua, "tick")) return false;

  // Args: Game.tick(dtMs)
  lua_pushinteger(L, dt_ms);

  if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
    return lua_report_error(L, "Game.tick");
  }
  return true;
}

bool bgi_lua_call_signal(BgiLua* lua, int sig, int a, int b, int data) {
  if (!lua || !lua->L) return false;
  lua_State* L = lua->L;

  if (!lua_push_game_method(lua, "signal")) return false;

  // Args: Game.signal(sig, a, b, data)
  lua_pushinteger(L, sig);
  lua_pushinteger(L, a);
  lua_pushinteger(L, b);
  lua_pushinteger(L, data);

  if (lua_pcall(L, 4, 0, 0) != LUA_OK) {
    return lua_report_error(L, "Game.signal");
  }
  return true;
}
