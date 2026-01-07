// ============================================================================
// core/bgi_runtime.c — BGI Runtime (AGI-ish loop, BangDev style) — v0.3
// ----------------------------------------------------------------------------
// This file is intentionally "bring-up friendly":
// - Object rendering is debug rectangles into SHADOW RAM.
// - Obj2Scrn triggers dirty-rect blits SHADOW->VIDEO.
// - VIDEO is converted to ARGB for the host.
//
// Once this pipeline is stable, you swap the debug draw with real cel blits.
// ============================================================================

#include "bgi_runtime.h"

#include <string.h>   // memset, memcpy
#include <stdlib.h>   // malloc, free

// ----------------------------------------------------------------------------
// Default allocator (matches BgiMemOps: alloc/free)
// ----------------------------------------------------------------------------
static void* rt_alloc_default(void* user, uint32_t size) {
  (void)user;
  return malloc((size_t)size);
}
static void rt_free_default(void* user, void* ptr) {
  (void)user;
  free(ptr);
}
static BgiMemOps rt_mem_default(void) {
  BgiMemOps m;
  m.alloc = rt_alloc_default;
  m.free  = rt_free_default;
  m.user  = NULL;
  return m;
}

// ----------------------------------------------------------------------------
// Small helpers for packed pixels
// ----------------------------------------------------------------------------
static inline BgiPix pix_make(uint8_t pri, uint8_t col) {
  return (BgiPix)(((pri & 0x0F) << 4) | (col & 0x0F));
}

// ----------------------------------------------------------------------------
// World ops fallback: naive CPU copy shadow->video for dirty rect
// ----------------------------------------------------------------------------
typedef struct RtBlitCtx {
  BgiWorld* w;
} RtBlitCtx;

static void rt_blit_shadow_to_video_fallback(void* user, int x, int y, int rw, int rh) {
  RtBlitCtx* ctx = (RtBlitCtx*)user;
  BgiSurface* s  = &ctx->w->surf;

  if (!s->shadow || !s->video) return;
  if (rw <= 0 || rh <= 0) return;

  if (x < 0) { rw += x; x = 0; }
  if (y < 0) { rh += y; y = 0; }
  if (x + rw > s->w) rw = s->w - x;
  if (y + rh > s->h) rh = s->h - y;
  if (rw <= 0 || rh <= 0) return;

  const int stride = s->stride; // bytes per row (BgiPix is 1 byte)
  for (int yy = 0; yy < rh; ++yy) {
    const BgiPix* src = s->shadow + (size_t)(y + yy) * (size_t)stride + (size_t)x;
    BgiPix*       dst = s->video  + (size_t)(y + yy) * (size_t)stride + (size_t)x;
    memcpy(dst, src, (size_t)rw);
  }
}

// ----------------------------------------------------------------------------
// Debug draw: rect into shadow ram at baseline position
// Baseline semantics:
// - obj->x,obj->y are baseline point (AGI style)
// - top-left = (x - cel_w/2, y - cel_h + 1)
// ----------------------------------------------------------------------------
static void rt_draw_rect_shadow(BgiWorld* w, const BgiAniObj* o, uint8_t col) {
  BgiSurface* s = &w->surf;
  if (!s->shadow) return;

  const int x0 = (int)o->x;
  const int y0 = (int)o->y - (int)o->cel_h + 1;
  const int rw = (int)o->cel_w;
  const int rh = (int)o->cel_h;

  // Clamp
  int sx = x0, sy = y0, sw = rw, sh = rh;
  if (sx < 0) { sw += sx; sx = 0; }
  if (sy < 0) { sh += sy; sy = 0; }
  if (sx + sw > s->w) sw = s->w - sx;
  if (sy + sh > s->h) sh = s->h - sy;
  if (sw <= 0 || sh <= 0) return;

  const BgiPix p = pix_make(o->pri, col);

  for (int y = 0; y < sh; ++y) {
    BgiPix* row = s->shadow + (size_t)(sy + y) * (size_t)s->stride + (size_t)sx;
    memset(row, p, (size_t)sw);
  }
}

static void rt_clear_shadow(BgiWorld* w, uint8_t pri, uint8_t col) {
  BgiSurface* s = &w->surf;
  if (!s->shadow) return;

  const BgiPix p = pix_make(pri, col);
  const size_t n = (size_t)s->w * (size_t)s->h;
  memset(s->shadow, p, n);
}

// ----------------------------------------------------------------------------
// Selectors for list building
// ----------------------------------------------------------------------------
static bool rt_select_updating(const BgiAniObj* obj, void* user) {
  (void)user;
  return (obj->control & BGI_OBJ_UPDATE) != 0;
}
static bool rt_select_stopped(const BgiAniObj* obj, void* user) {
  (void)user;
  return (obj->control & BGI_OBJ_STOPPED) != 0;
}

// ----------------------------------------------------------------------------
// Public API — objects
// ----------------------------------------------------------------------------
BgiRtObj* bgi_runtime_get_obj(BgiRuntime* rt, uint8_t id) {
  if (!rt) return NULL;
  if (id >= BGI_RT_MAX_OBJS) return NULL;
  if (!rt->objs[id].in_use) return NULL;
  return &rt->objs[id];
}

BgiRtObj* bgi_runtime_spawn_obj(BgiRuntime* rt, uint8_t id,
                                int x, int y, int cel_w, int cel_h,
                                uint8_t pri, uint16_t control, uint8_t col) {
  if (!rt) return NULL;
  if (id >= BGI_RT_MAX_OBJS) return NULL;

  BgiRtObj* ro = &rt->objs[id];
  memset(ro, 0, sizeof(*ro));

  ro->in_use = true;
  ro->col    = (uint8_t)(col & 0x0F);

  ro->o.id    = id;
  ro->o.x     = (uint8_t)x;
  ro->o.y     = (uint8_t)y;
  ro->o.cel_w = (uint8_t)cel_w;
  ro->o.cel_h = (uint8_t)cel_h;
  ro->o.prev_x = ro->o.x;
  ro->o.prev_y = ro->o.y;
  ro->o.prev_cel_w = ro->o.cel_w;
  ro->o.prev_cel_h = ro->o.cel_h;
  ro->o.pri   = (uint8_t)(pri & 0x0F);
  ro->o.control = control;

  return ro;
}

void bgi_runtime_kill_obj(BgiRuntime* rt, uint8_t id) {
  if (!rt) return;
  if (id >= BGI_RT_MAX_OBJS) return;
  rt->objs[id].in_use = false;
  memset(&rt->objs[id].o, 0, sizeof(rt->objs[id].o));
}

BgiRtObj* bgi_runtime_ensure_ego(BgiRuntime* rt) {
  if (!rt) return NULL;
  if (rt->objs[0].in_use) return &rt->objs[0];

  // Default ego: visible + updating + animated
  const int ew = 6, eh = 10;
  const int ex = (rt->w / 2) - (ew / 2); // x is LEFT
  const int ey = (rt->h / 2);            // y is BASELINE

  return bgi_runtime_spawn_obj(
    rt, 0,
    ex, ey,
    ew, eh,
    4,
    (uint16_t)(BGI_OBJ_UPDATE | BGI_OBJ_ANIMATED),
    14
  );
}

// ----------------------------------------------------------------------------
// Public API — lifecycle
// ----------------------------------------------------------------------------
bool bgi_runtime_init(BgiRuntime* rt, const BgiRuntimeConfig* cfg) {
  if (!rt || !cfg) return false;
  if (cfg->fb_w <= 0 || cfg->fb_h <= 0) return false;

  memset(rt, 0, sizeof(*rt));

  rt->w = cfg->fb_w;
  rt->h = cfg->fb_h;

  rt->running   = true;
  rt->paused    = false;
  rt->user_ctrl = true;

  // Allocator
  BgiMemOps mem = cfg->mem;
  if (!mem.alloc || !mem.free) mem = rt_mem_default();

  // Allocate surfaces (packed BgiPix bytes)
  const size_t n = (size_t)rt->w * (size_t)rt->h;
  rt->shadow_pixels = (BgiPix*)mem.alloc(mem.user, (uint32_t)n);
  rt->video_pixels  = (BgiPix*)mem.alloc(mem.user, (uint32_t)n);

  if (!rt->shadow_pixels || !rt->video_pixels) {
    if (rt->shadow_pixels) mem.free(mem.user, rt->shadow_pixels);
    if (rt->video_pixels)  mem.free(mem.user, rt->video_pixels);
    memset(rt, 0, sizeof(*rt));
    return false;
  }

  // World surface
  rt->world.surf.w      = rt->w;
  rt->world.surf.h      = rt->h;
  rt->world.surf.stride = rt->w; // 1 byte per pixel
  rt->world.surf.shadow = rt->shadow_pixels;
  rt->world.surf.video  = rt->video_pixels;
  rt->world.surf.pic_visible = true;

  // World ops: user provided or fallback CPU copy
  rt->world.ops = cfg->world_ops;
  if (!rt->world.ops.blit_shadow_to_video) {
    static RtBlitCtx ctx; // single instance is fine for bring-up
    ctx.w = &rt->world;

    rt->world.ops.blit_shadow_to_video = rt_blit_shadow_to_video_fallback;
    rt->world.ops.user = &ctx;
  }

  // Build priority table (classic AGI default)
  bgi_build_priority_table(&rt->world, rt->h);

  // ObjSys (SaveAreas)
  bgi_objsys_init(&rt->objsys, mem);

  // Clear surfaces
  rt_clear_shadow(&rt->world, 4, 0);
  // For bring-up: keep video identical to shadow initially
  memcpy(rt->video_pixels, rt->shadow_pixels, n);

  // Init ego + vars
  (void)bgi_runtime_ensure_ego(rt);
  bgi_var_set(rt->var, BGI_VAR_EGODIR, 6);

  rt->prev_score    = bgi_var_get(rt->var, BGI_VAR_SCORE);
  rt->prev_sound_on = bgi_flag_get(rt->flag, BGI_FLAG_SOUNDON);

  return true;
}

void bgi_runtime_shutdown(BgiRuntime* rt) {
  if (!rt) return;

  // Free all SaveAreas first
  bgi_objsys_free_all(&rt->objsys);

  // Free surfaces using the same memops stored in objsys
  BgiMemOps mem = rt->objsys.mem;
  if (!mem.alloc || !mem.free) mem = rt_mem_default();

  if (rt->shadow_pixels) mem.free(mem.user, rt->shadow_pixels);
  if (rt->video_pixels)  mem.free(mem.user, rt->video_pixels);

  memset(rt, 0, sizeof(*rt));
}

// ----------------------------------------------------------------------------
// Input -> EGODIR (simple 4-way bring-up mapping)
// ----------------------------------------------------------------------------
static void rt_userin(BgiRuntime* rt, const BgiRuntimeInput* in) {
  int dir = (int)bgi_var_get(rt->var, BGI_VAR_EGODIR);

  if (in->left  && !in->right && !in->up && !in->down) dir = 2;
  if (in->right && !in->left  && !in->up && !in->down) dir = 6;
  if (in->up    && !in->down  && !in->left && !in->right) dir = 0;
  if (in->down  && !in->up    && !in->left && !in->right) dir = 4;

  bgi_var_set(rt->var, BGI_VAR_EGODIR, (uint8_t)dir);

  if (in->cancel) rt->paused = !rt->paused;
}

// ----------------------------------------------------------------------------
// Minimal movement for Ego (bring-up)
// ----------------------------------------------------------------------------
static void rt_move_ego(BgiRuntime* rt) {
  BgiRtObj* ego = bgi_runtime_get_obj(rt, 0);
  if (!ego) return;

  // Save previous (dirty union)
  ego->o.prev_x     = ego->o.x;
  ego->o.prev_y     = ego->o.y;
  ego->o.prev_cel_w = ego->o.cel_w;
  ego->o.prev_cel_h = ego->o.cel_h;

  const int dir = (int)bgi_var_get(rt->var, BGI_VAR_EGODIR);
  int dx = 0, dy = 0;
  if (dir == 2) dx = -1;
  if (dir == 6) dx =  1;
  if (dir == 0) dy = -1;
  if (dir == 4) dy =  1;

  int nx = (int)ego->o.x + dx;
  int ny = (int)ego->o.y + dy;

  // Horizon clamp if desired (AGI-ish)
  const int horizon = (int)bgi_var_get(rt->var, BGI_VAR_HORIZON);
  if (((ego->o.control & BGI_OBJ_IGNRHRZ) == 0) && ny <= horizon) ny = horizon + 1;

  // Clamp to surface bounds (baseline-aware-ish)
  if (nx < 0) nx = 0;
  if (ny < 0) ny = 0;
  if (nx > rt->w - 1) nx = rt->w - 1;
  if (ny > rt->h - 1) ny = rt->h - 1;

  ego->o.x = (uint8_t)nx;
  ego->o.y = (uint8_t)ny;

  // CanBeHere check (baseline scan). If blocked, revert.
  if (!bgi_can_be_here(&rt->world, &ego->o)) {
    ego->o.x = ego->o.prev_x;
    ego->o.y = ego->o.prev_y;
  }
}

// ----------------------------------------------------------------------------
// Build temporary arrays of core objects for list building
// ----------------------------------------------------------------------------
static int rt_gather_core_objs(BgiRuntime* rt, BgiAniObj* out, int cap) {
  int n = 0;
  for (int i = 0; i < BGI_RT_MAX_OBJS && n < cap; ++i) {
    if (!rt->objs[i].in_use) continue;
    out[n++] = rt->objs[i].o;
  }
  return n;
}

static void rt_scatter_core_objs(BgiRuntime* rt, const BgiAniObj* in, int n) {
  // Write back updated core state by id
  for (int i = 0; i < n; ++i) {
    const uint8_t id = in[i].id;
    if (id >= BGI_RT_MAX_OBJS) continue;
    if (!rt->objs[id].in_use) continue;
    rt->objs[id].o = in[i];
  }
}

// ----------------------------------------------------------------------------
// Main tick
// ----------------------------------------------------------------------------
bool bgi_runtime_step(BgiRuntime* rt, const BgiRuntimeInput* in) {
  if (!rt || !in) return false;
  if (!rt->running) return false;

  if (in->quit) {
    rt->running = false;
    return false;
  }

  rt_userin(rt, in);

  if (rt->paused) return true;

  // Minimal bring-up movement
  rt_move_ego(rt);

  // --- Classic AGI-ish pipeline --------------------------------------------

  // 1) Restore updating object backgrounds (and free saveareas)
  bgi_restore_objlist(&rt->world, &rt->objsys, &rt->objsys.updating);

  // 2) Clear shadow to "picture" (we keep a flat background for now)
  rt_clear_shadow(&rt->world, 4, 0);

  // 3) Gather objects to a temp array (objlist expects contiguous array)
  BgiAniObj tmp[BGI_RT_MAX_OBJS];
  const int tmp_n = rt_gather_core_objs(rt, tmp, BGI_RT_MAX_OBJS);

  // 4) Rebuild updating list (selected objects)
  BgiObjList upd = {0};
  bgi_make_objlist(&rt->world, &rt->objsys, tmp, tmp_n, rt_select_updating, NULL, &upd);
  rt->objsys.updating = upd;

  // 5) Insert updating objects back-to-front:
  //    - saves background into SaveAreas
  //    - should draw object into shadow (we do debug rects before insert)
  //
  // For bring-up: draw all objects into shadow BEFORE list insertion.
  for (int i = 0; i < BGI_RT_MAX_OBJS; ++i) {
    if (!rt->objs[i].in_use) continue;
    rt_draw_rect_shadow(&rt->world, &rt->objs[i].o, rt->objs[i].col);
  }

  bgi_list_in_back(&rt->world, &rt->objsys, &rt->objsys.updating);

  // 6) Copy objects to screen (dirty rect blits shadow->video)
  bgi_list_to_screen(&rt->world, &rt->objsys.updating);

  // 7) Scatter back any core object changes (if list code mutated them)
  rt_scatter_core_objs(rt, tmp, tmp_n);

  return true;
}

// ----------------------------------------------------------------------------
// Rendering: packed video -> ARGB8888
// ----------------------------------------------------------------------------
static uint32_t rt_palette_argb(uint8_t col) {
  // Simple readable 16-color palette for bring-up.
  // You can swap this later for EGA/AGI palette rules.
  static const uint32_t pal[16] = {
    0xFF000000u, 0xFF202020u, 0xFF4040A0u, 0xFF40A040u,
    0xFFA04040u, 0xFF40A0A0u, 0xFFA040A0u, 0xFFA0A040u,
    0xFF606060u, 0xFF808080u, 0xFF6060FFu, 0xFF60FF60u,
    0xFFFF6060u, 0xFF60FFFFu, 0xFFFF60FFu, 0xFFFFFF60u,
  };
  return pal[col & 0x0F];
}

void bgi_runtime_render_argb(const BgiRuntime* rt, uint32_t* fb, int fb_w, int fb_h) {
  if (!rt || !fb) return;
  if (fb_w <= 0 || fb_h <= 0) return;
  if (!rt->world.surf.video) return;

  const BgiSurface* s = &rt->world.surf;

  const int rw = (s->w < fb_w) ? s->w : fb_w;
  const int rh = (s->h < fb_h) ? s->h : fb_h;

  // Clear
  const uint32_t bg = 0xFF101018u;
  for (int i = 0; i < fb_w * fb_h; ++i) fb[i] = bg;

  // Convert packed pixels
  for (int y = 0; y < rh; ++y) {
    const BgiPix* src = s->video + (size_t)y * (size_t)s->stride;
    uint32_t* dst = fb + (size_t)y * (size_t)fb_w;
    for (int x = 0; x < rw; ++x) {
      const uint8_t col = (uint8_t)(src[x] & 0x0F);
      dst[x] = rt_palette_argb(col);
    }
  }

  // Simple pause overlay band
  if (rt->paused) {
    const int y0 = fb_h / 2 - 8;
    const int y1 = y0 + 16;
    for (int y = y0; y < y1; ++y) {
      if (y < 0 || y >= fb_h) continue;
      uint32_t* row = fb + (size_t)y * (size_t)fb_w;
      for (int x = 0; x < fb_w; ++x) row[x] = 0xAA000000u;
    }
  }
}
