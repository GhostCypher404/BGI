// ============================================================================
// core/aniobj.h — BGI Animated Objects (AGI-inspired, modern C API)
// ----------------------------------------------------------------------------
// This module is the "missing bridge" between classic AGI object logic and a
// modern BGI runtime.
//
// Key ideas carried from AGI:
// - Shadow RAM stores packed pixels: [priority:4 | color:4]
// - "Can be here" checks sample the object's *baseline* priority pixels
// - "Obj2Scrn" updates the screen by blitting the union of current+previous cels
//
// You provide a BgiWorldOps implementation (callbacks) to connect this logic
// to your renderer/backends.
//
// Usage (typical frame):
//   1) Update obj->x / obj->y / obj->cel_w / obj->cel_h as your game decides
//   2) if (!bgi_can_be_here(&world, obj)) { ... fix position ... }
//   3) bgi_obj_to_screen(&world, obj)  // blit dirty rect (shadow->video)
//
// ============================================================================

#ifndef BGI_ANIOBJ_H
#define BGI_ANIOBJ_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Shadow/video pixel: high nibble = priority (0..15), low nibble = color (0..15)
typedef uint8_t BgiPix;

// ------------------------------------
// Control flags (AGI-ish, but clean)
// ------------------------------------
enum BgiObjControl : uint16_t {
  BGI_OBJ_DRAWN     = 1u << 0,  // currently drawn on screen (has valid previous rect)
  BGI_OBJ_UPDATE    = 1u << 1,  // participates in update list
  BGI_OBJ_ANIMATED  = 1u << 2,  // treated as animated object
  BGI_OBJ_FIXEDPRI  = 1u << 3,  // priority is fixed (do not derive from y-band)
  BGI_OBJ_IGNRHRZ   = 1u << 4,  // ignores horizon clamp
  BGI_OBJ_IGNRBLK   = 1u << 5,  // ignores priority-1 blocks
  BGI_OBJ_PRICTRL1  = 1u << 8,  // must be entirely on water (priority==3)
  BGI_OBJ_PRICTRL2  = 1u << 11, // must NOT be entirely on water (must touch land)
  BGI_OBJ_STOPPED   = 1u << 12  // movement requested but position didn't change
};

// ------------------------------------
// "System flags" (optional hooks)
// ------------------------------------
// In AGI, CanBHere updated global flags for Ego:
// - HITSPEC (hit priority 2)
// - ONWATER (entirely on water)
//
// In BGI we expose this as optional callbacks.
typedef enum BgiSysFlag {
  BGI_SYSFLAG_HITSPEC = 0,
  BGI_SYSFLAG_ONWATER = 1,
} BgiSysFlag;

// ------------------------------------
// World surface: packed shadow + packed video
// ------------------------------------
typedef struct BgiSurface {
  int w;        // pixels
  int h;        // pixels
  int stride;   // bytes per row
  BgiPix* shadow; // packed [pri|col]
  BgiPix* video;  // packed [pri|col] or color-only if your backend wants
  bool pic_visible;
} BgiSurface;

// ------------------------------------
// Hooks to connect logic to your engine
// ------------------------------------
typedef struct BgiWorldOps {
  // Blit a rectangle from shadow to video (dirty rect update).
  // x,y,w,h are pixel coordinates in surface space.
  void (*blit_shadow_to_video)(void* user, int x, int y, int w, int h);

  // Optional: set/reset "system flags" (for Ego feedback).
  // If NULL, flags are ignored.
  void (*set_sysflag)(void* user, BgiSysFlag flag);
  void (*reset_sysflag)(void* user, BgiSysFlag flag);

  void* user;
} BgiWorldOps;

typedef struct BgiWorld {
  BgiSurface surf;
  BgiWorldOps ops;

  // Priority lookup table (AGI-style):
  // For each Y line, stores the derived priority band (0..15).
  // Build it once via bgi_build_priority_table().
  uint8_t pri_tbl[256]; // enough for typical 168/200 heights
} BgiWorld;

// ------------------------------------
// Cel / object state
// ------------------------------------
typedef struct BgiAniObj {
  // Identity
  uint8_t id;     // 0 = Ego by convention (you can change, but keep consistent)

  // Baseline position (AGI semantics): x,y refer to the baseline point.
  uint8_t x;
  uint8_t y;

  // Cel dimensions (pixels)
  uint8_t cel_w;
  uint8_t cel_h;

  // Previous baseline position (for dirty-rect union)
  uint8_t prev_x;
  uint8_t prev_y;

  // Previous cel dimensions (when views change)
  uint8_t prev_cel_w;
  uint8_t prev_cel_h;

  // Derived/fixed priority (0..15)
  uint8_t pri;

  // Control flags
  uint16_t control;
} BgiAniObj;

// ------------------------------------
// API
// ------------------------------------

// Builds an AGI-like priority table.
// Classic AGI: band0 = 48 lines of priority 4, then 12 lines per band up to 14.
// You can tweak this later, but start with the classic behavior.
void bgi_build_priority_table(BgiWorld* w, int pic_rows);

// Converts (x,y) to a shadow offset (clamped).
// Returns -1 if outside.
int bgi_shadow_ofs(const BgiWorld* w, int x, int y);

// AGI-like CanBHere:
// - derives priority from y-band unless FIXEDPRI
// - scans baseline pixels in shadow for priority rules
// - returns true if object can stand at current x/y
bool bgi_can_be_here(BgiWorld* w, BgiAniObj* obj);

// AGI-like Obj2Scrn:
// - if picture not visible, does nothing
// - computes union rect of current+previous cel bounds
// - calls ops.blit_shadow_to_video(user, rect)
void bgi_obj_to_screen(BgiWorld* w, BgiAniObj* obj);

#ifdef __cplusplus
}
#endif

#endif // BGI_ANIOBJ_H
