// ============================================================================
// core/aniobj.c — BGI Animated Objects (AGI-inspired implementation)
// ============================================================================

#include "aniobj.h"
#include <string.h>

static inline uint8_t bgi_pix_pri(BgiPix p) { return (uint8_t)(p >> 4); }
static inline uint8_t bgi_pix_col(BgiPix p) { return (uint8_t)(p & 0x0F); }
static inline BgiPix bgi_pix_make(uint8_t pri, uint8_t col) {
  return (BgiPix)(((pri & 0x0F) << 4) | (col & 0x0F));
}

void bgi_build_priority_table(BgiWorld* w, int pic_rows) {
  // Classic AGI rule:
  // - First 48 lines: priority 4
  // - Then 12 lines per priority band, increasing up to 14
  // - (priority 15 is reserved for "ignore priority lines" behavior)
  //
  // If your surface height differs, pass your height and we fill up to it.
  if (!w) return;
  if (pic_rows < 0) pic_rows = 0;
  if (pic_rows > (int)sizeof(w->pri_tbl)) pic_rows = (int)sizeof(w->pri_tbl);

  int y = 0;
  uint8_t pri = 4;

  // band 0
  for (int i = 0; i < 48 && y < pic_rows; ++i, ++y) w->pri_tbl[y] = pri;

  // bands 1..10-ish
  while (y < pic_rows) {
    if (pri >= 14) {
      // Fill remainder with 14
      while (y < pic_rows) w->pri_tbl[y++] = 14;
      break;
    }
    pri++;
    for (int i = 0; i < 12 && y < pic_rows; ++i, ++y) w->pri_tbl[y] = pri;
  }
}

int bgi_shadow_ofs(const BgiWorld* w, int x, int y) {
  if (!w) return -1;
  const BgiSurface* s = &w->surf;
  if (!s->shadow) return -1;
  if (x < 0 || y < 0 || x >= s->w || y >= s->h) return -1;
  return y * s->stride + x;
}

bool bgi_can_be_here(BgiWorld* w, BgiAniObj* obj) {
  if (!w || !obj) return false;
  BgiSurface* s = &w->surf;
  if (!s->shadow) return false;

  // Derive priority from Y band unless fixed.
  if ((obj->control & BGI_OBJ_FIXEDPRI) == 0) {
    const int y = (int)obj->y;
    if (y >= 0 && y < (int)sizeof(w->pri_tbl)) obj->pri = w->pri_tbl[y];
    else obj->pri = 14;
  }

  // Priority 15 == "ignore priority lines" (AGI behavior).
  if (obj->pri == 15) {
    // Still update ego flags as "not on water / not hit spec" deterministically.
    if (obj->id == 0 && w->ops.reset_sysflag) {
      w->ops.reset_sysflag(w->ops.user, BGI_SYSFLAG_HITSPEC);
      w->ops.reset_sysflag(w->ops.user, BGI_SYSFLAG_ONWATER);
    }
    return true;
  }

  // Baseline scan: sample shadow priorities along baseline pixels.
  const int x0 = (int)obj->x;
  const int y0 = (int)obj->y;
  const int len = (int)obj->cel_w;

  bool can = true;
  bool entirely_on_water = true;
  bool hit_spec_pri2 = false;

  // Walk pixels [x0 .. x0+len-1] at y0, clamped.
  for (int i = 0; i < len; ++i) {
    const int x = x0 + i;
    const int ofs = bgi_shadow_ofs(w, x, y0);
    if (ofs < 0) { can = false; break; } // off-picture => cannot
    const uint8_t pri = bgi_pix_pri(s->shadow[ofs]);

    if (pri == 0) { can = false; break; } // "can't be on priority zero"

    if (pri != 3) entirely_on_water = false; // water is priority 3

    if (pri == 1) {
      if ((obj->control & BGI_OBJ_IGNRBLK) == 0) { can = false; break; }
    } else if (pri == 2) {
      hit_spec_pri2 = true;
    }
  }

  if (can) {
    if (!entirely_on_water) {
      // Must be entirely on water?
      if ((obj->control & BGI_OBJ_PRICTRL1) != 0) can = false;
    } else {
      // Must be touching land?
      if ((obj->control & BGI_OBJ_PRICTRL2) != 0) can = false;
    }
  }

  // Ego-only system flags (optional)
  if (obj->id == 0) {
    if (hit_spec_pri2) {
      if (w->ops.set_sysflag) w->ops.set_sysflag(w->ops.user, BGI_SYSFLAG_HITSPEC);
    } else {
      if (w->ops.reset_sysflag) w->ops.reset_sysflag(w->ops.user, BGI_SYSFLAG_HITSPEC);
    }

    if (entirely_on_water) {
      if (w->ops.set_sysflag) w->ops.set_sysflag(w->ops.user, BGI_SYSFLAG_ONWATER);
    } else {
      if (w->ops.reset_sysflag) w->ops.reset_sysflag(w->ops.user, BGI_SYSFLAG_ONWATER);
    }
  }

  return can;
}

static void bgi_bounds_from_baseline(int base_x, int base_y, int w, int h,
                                     int* out_x, int* out_y, int* out_w, int* out_h) {
  // In AGI, baseline is the bottom of the cel.
  // Top-left = (base_x, base_y - (h-1))
  *out_x = base_x;
  *out_y = base_y - (h - 1);
  *out_w = w;
  *out_h = h;
}

void bgi_obj_to_screen(BgiWorld* w, BgiAniObj* obj) {
  if (!w || !obj) return;
  if (!w->ops.blit_shadow_to_video) return;

  BgiSurface* s = &w->surf;
  if (!s->pic_visible) return;

  // Compute bounds for current and previous cel, then union.
  int cx, cy, cw, ch;
  int px, py, pw, ph;

  bgi_bounds_from_baseline((int)obj->x, (int)obj->y, (int)obj->cel_w, (int)obj->cel_h,
                          &cx, &cy, &cw, &ch);

  // If object was never drawn, pretend prev == current (first draw).
  if ((obj->control & BGI_OBJ_DRAWN) == 0) {
    obj->prev_x = obj->x;
    obj->prev_y = obj->y;
    obj->prev_cel_w = obj->cel_w;
    obj->prev_cel_h = obj->cel_h;
  }

  bgi_bounds_from_baseline((int)obj->prev_x, (int)obj->prev_y,
                          (int)obj->prev_cel_w, (int)obj->prev_cel_h,
                          &px, &py, &pw, &ph);

  int x0 = (cx < px) ? cx : px;
  int y0 = (cy < py) ? cy : py;
  int x1 = ((cx + cw) > (px + pw)) ? (cx + cw) : (px + pw);
  int y1 = ((cy + ch) > (py + ph)) ? (cy + ch) : (py + ph);

  // Clamp to surface
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > s->w) x1 = s->w;
  if (y1 > s->h) y1 = s->h;

  const int rw = x1 - x0;
  const int rh = y1 - y0;
  if (rw <= 0 || rh <= 0) return;

  // Blit dirty rect.
  w->ops.blit_shadow_to_video(w->ops.user, x0, y0, rw, rh);

  // Update previous state.
  obj->prev_x = obj->x;
  obj->prev_y = obj->y;
  obj->prev_cel_w = obj->cel_w;
  obj->prev_cel_h = obj->cel_h;
  obj->control |= BGI_OBJ_DRAWN;
}
