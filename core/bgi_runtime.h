// ============================================================================
// core/bgi_runtime.h — BGI Runtime (AGI-ish loop, BangDev style) — v0.3
// ----------------------------------------------------------------------------
// Goal
// - Provide an AGI-inspired frame loop over the existing core modules:
//     * aniobj.h   (CanBHere / Obj2Scrn semantics)
//     * objlist.h  (SaveAreas + Update/Stopped lists)
// - Platform-agnostic. No SDL includes.
// - Host drives input + timing. Runtime drives object update + blit scheduling.
//
// What this runtime DOES (now)
// - Owns a BgiWorld surface (shadow+video packed BgiPix).
// - Owns a small object pool (runtime wrapper around BgiAniObj).
// - Executes the classic pipeline per tick:
//
//     Restore backgrounds of updating objects
//     Rebuild lists (updating/stopped) from object pool
//     Insert objects in back (saves background + draws into shadow)
//     Copy to screen (dirty rect blits shadow->video)
//
// - Converts packed video to ARGB8888 for the host.
//
// What this runtime does NOT do (yet)
// - Real cel rendering from view/loop/cel assets (we draw debug rects).
// - Script VM logic scanning (you can plug Lua/Wren later).
//
// ----------------------------------------------------------------------------
// Integration model
// - Your game "main" includes this header and calls:
//
//     bgi_runtime_init(...)
//     bgi_runtime_step(...)
//     bgi_runtime_render(...)
//
// - Your gameplay code (Lua glue, etc.) can spawn/update objects through the
//   runtime object API below.
// ============================================================================

#ifndef BGI_RUNTIME_H
#define BGI_RUNTIME_H

#include <stdint.h>
#include <stdbool.h>

#include "aniobj.h"
#include "objlist.h"
#include "game.h"     // var/flag helpers + IDs (single source of truth)

#ifdef __cplusplus
extern "C" {
#endif

// ----------------------------------------------------------------------------
// Neutral input (host fills this; NOT tied to SDL or joystick ABI)
// ----------------------------------------------------------------------------
typedef struct BgiRuntimeInput {
  bool left;
  bool right;
  bool up;
  bool down;

  bool action; // optional
  bool cancel; // optional (pause toggle default)
  bool quit;   // host sets on window close
} BgiRuntimeInput;

// ----------------------------------------------------------------------------
// Runtime config
// ----------------------------------------------------------------------------
typedef struct BgiRuntimeConfig {
  int fb_w;        // surface width (pixels)
  int fb_h;        // surface height (pixels)

  // Optional custom allocator for SaveAreas + surfaces.
  // If alloc/free are NULL, runtime falls back to malloc/free.
  BgiMemOps mem;

  // Optional: world ops. If blit_shadow_to_video is NULL, runtime will do a
  // naive CPU copy shadow->video for the dirty rect (still useful for bring-up).
  BgiWorldOps world_ops;
} BgiRuntimeConfig;

// ----------------------------------------------------------------------------
// Runtime object wrapper
// ----------------------------------------------------------------------------
enum {
  BGI_RT_MAX_OBJS = 32, // includes Ego (id 0) by convention
};

typedef struct BgiRtObj {
  BgiAniObj o;     // core object state (baseline semantics)
  uint8_t   col;   // debug color (0..15) used by runtime debug renderer
  bool      in_use;
} BgiRtObj;

// ----------------------------------------------------------------------------
// Runtime state
// ----------------------------------------------------------------------------
typedef struct BgiRuntime {
  // AGI-ish globals (public for now; keep consistent with game.h helpers)
  uint8_t var[256];
  uint8_t flag[256];

  // World + object system (SaveAreas + lists)
  BgiWorld  world;
  BgiObjSys objsys;

  // Surfaces owned by runtime (packed BgiPix)
  BgiPix* shadow_pixels;
  BgiPix* video_pixels;

  // Object pool
  BgiRtObj objs[BGI_RT_MAX_OBJS];

  // Control flags
  bool user_ctrl;
  bool paused;
  bool running;

  // Dimensions
  int w;
  int h;

  // Status line bookkeeping (optional)
  uint8_t prev_score;
  bool    prev_sound_on;
} BgiRuntime;

// ----------------------------------------------------------------------------
// API — lifecycle
// ----------------------------------------------------------------------------
bool bgi_runtime_init(BgiRuntime* rt, const BgiRuntimeConfig* cfg);
void bgi_runtime_shutdown(BgiRuntime* rt);

// One fixed simulation tick. Returns false if runtime wants to quit.
bool bgi_runtime_step(BgiRuntime* rt, const BgiRuntimeInput* in);

// ----------------------------------------------------------------------------
// API — object access (gameplay-facing)
// ----------------------------------------------------------------------------

// Fetch a runtime object slot by id (0..BGI_RT_MAX_OBJS-1).
// Returns NULL if out of range or not in use.
BgiRtObj* bgi_runtime_get_obj(BgiRuntime* rt, uint8_t id);

// Spawn or reset an object by id.
// If the slot is already in use, it will be overwritten (safe for bring-up).
BgiRtObj* bgi_runtime_spawn_obj(BgiRuntime* rt, uint8_t id,
                                int x, int y, int cel_w, int cel_h,
                                uint8_t pri, uint16_t control, uint8_t col);

// Kill object by id (removes from lists next frame).
void bgi_runtime_kill_obj(BgiRuntime* rt, uint8_t id);

// Convenience: ensure Ego exists at id 0.
BgiRtObj* bgi_runtime_ensure_ego(BgiRuntime* rt);

// ----------------------------------------------------------------------------
// Rendering
// ----------------------------------------------------------------------------

// Convert packed video (BgiPix) to ARGB8888.
void bgi_runtime_render_argb(const BgiRuntime* rt, uint32_t* fb_argb8888, int fb_w, int fb_h);

// Back-compat name used by your current core/main.c.
static inline void bgi_runtime_render(const BgiRuntime* rt, uint32_t* fb_argb8888, int fb_w, int fb_h) {
  bgi_runtime_render_argb(rt, fb_argb8888, fb_w, fb_h);
}

#ifdef __cplusplus
}
#endif

#endif // BGI_RUNTIME_H
