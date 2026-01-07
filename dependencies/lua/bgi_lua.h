// ============================================================================
// dependencies/lua/bgi_lua.h — Minimal Lua host for BangDev BGI (C11)
// ----------------------------------------------------------------------------
// Loads a Lua game script that returns/defines a global table `Game` with:
//   Game.boot()
//   Game.tick(dtMs)
//   Game.signal(sig, a, b, data)
//
// Additionally, this host can expose a tiny Runtime API to Lua via a global
// table `RT` (bind_runtime):
//   RT.spawn(id, x, y, w, h, pri [, control [, col]]) -> bool
//   RT.kill(id)
//   RT.get_pos(id) -> x, y
//   RT.set_pos(id, x, y) -> bool
//   RT.set_var(i, v)
//   RT.get_var(i) -> v
//   RT.set_flag(i, on)
//   RT.get_flag(i) -> bool
//
// Notes
// - Calls are plain functions (no implicit self).
// - This file stays minimal by design.
// ============================================================================

#ifndef BGI_LUA_H
#define BGI_LUA_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lua_State lua_State;

typedef struct BgiLua {
  lua_State* L;
  int game_ref; // registry reference to the Game table
} BgiLua;

// ----------------------------------------------------------------------------
// Lifecycle
// ----------------------------------------------------------------------------
bool bgi_lua_init(BgiLua* lua);
void bgi_lua_shutdown(BgiLua* lua);

// Load game script (Lua file). Expects `Game` table (global or returned).
bool bgi_lua_load_game(BgiLua* lua, const char* script_path);

// ----------------------------------------------------------------------------
// Runtime binding (optional)
// ----------------------------------------------------------------------------
// Binds a runtime pointer and exposes RT.* API to Lua.
// Safe to call after bgi_lua_init() (before or after loading the script).
bool bgi_lua_bind_runtime(BgiLua* lua, void* runtime_ptr);

// ----------------------------------------------------------------------------
// Calls
// ----------------------------------------------------------------------------
bool bgi_lua_call_boot(BgiLua* lua);
bool bgi_lua_call_tick(BgiLua* lua, int dt_ms);
bool bgi_lua_call_signal(BgiLua* lua, int sig, int a, int b, int data);

#ifdef __cplusplus
}
#endif

#endif // BGI_LUA_H
