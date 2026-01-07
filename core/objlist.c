// ============================================================================
// core/objlist.c — BGI SaveAreas + Object Lists (AGI-inspired implementation)
// ============================================================================

#include "objlist.h"
#include "aniobj.h"
#include <stdlib.h>
#include <string.h>

static void* bgi_alloc(BgiObjSys* sys, uint32_t size) {
  if (sys->mem.alloc) return sys->mem.alloc(sys->mem.user, size);
  return malloc(size);
}
static void bgi_free(BgiObjSys* sys, void* ptr) {
  if (!ptr) return;
  if (sys->mem.free) sys->mem.free(sys->mem.user, ptr);
  else free(ptr);
}

void bgi_objsys_init(BgiObjSys* sys, BgiMemOps mem) {
  if (!sys) return;
  memset(sys, 0, sizeof(*sys));
  sys->mem = mem;
}

static void bgi_free_objlist(BgiObjSys* sys, BgiObjList* list) {
  if (!sys || !list) return;
  BgiSaveArea* sp = list->head;
  while (sp) {
    BgiSaveArea* next = sp->next;
    bgi_free(sys, sp->bitmap);
    bgi_free(sys, sp);
    sp = next;
  }
  list->head = list->tail = NULL;
}

void bgi_objsys_free_all(BgiObjSys* sys) {
  if (!sys) return;
  bgi_free_objlist(sys, &sys->updating);
  bgi_free_objlist(sys, &sys->stopped);
}

static void bgi_bounds_from_baseline(const BgiAniObj* obj, int* x, int* y, int* w, int* h) {
  *x = (int)obj->x;
  *y = (int)obj->y - ((int)obj->cel_h - 1);
  *w = (int)obj->cel_w;
  *h = (int)obj->cel_h;
}

// Save back: copy video->bitmap (rect covering the object)
static void bgi_save_back(BgiWorld* w, BgiSaveArea* sp) {
  if (!w || !sp) return;
  BgiSurface* s = &w->surf;
  if (!s->video || !sp->bitmap) return;

  const int x0 = sp->x;
  const int y0 = sp->y;
  const int rw = sp->w;
  const int rh = sp->h;

  for (int y = 0; y < rh; ++y) {
    const int sy = y0 + y;
    if (sy < 0 || sy >= s->h) continue;
    const int src_ofs = sy * s->stride + x0;
    const int dst_ofs = y * rw;
    memcpy(&sp->bitmap[dst_ofs], &s->video[src_ofs], (size_t)rw);
  }
}

// Restore back: copy bitmap->video
static void bgi_restore_back(BgiWorld* w, BgiSaveArea* sp) {
  if (!w || !sp) return;
  BgiSurface* s = &w->surf;
  if (!s->video || !sp->bitmap) return;

  const int x0 = sp->x;
  const int y0 = sp->y;
  const int rw = sp->w;
  const int rh = sp->h;

  for (int y = 0; y < rh; ++y) {
    const int sy = y0 + y;
    if (sy < 0 || sy >= s->h) continue;
    const int dst_ofs = sy * s->stride + x0;
    const int src_ofs = y * rw;
    memcpy(&s->video[dst_ofs], &sp->bitmap[src_ofs], (size_t)rw);
  }
}

void bgi_restore_objlist(BgiWorld* w, BgiObjSys* sys, BgiObjList* list) {
  if (!w || !sys || !list) return;
  for (BgiSaveArea* sp = list->head; sp; sp = sp->next) {
    bgi_restore_back(w, sp);
  }
  bgi_free_objlist(sys, list);
}

static BgiSaveArea* bgi_get_savearea(BgiWorld* w, BgiObjSys* sys, BgiAniObj* obj) {
  if (!w || !sys || !obj) return NULL;

  int x, y, rw, rh;
  bgi_bounds_from_baseline(obj, &x, &y, &rw, &rh);

  // Clamp within surface.
  if (x < 0) { rw += x; x = 0; }
  if (y < 0) { rh += y; y = 0; }
  if (x + rw > w->surf.w) rw = w->surf.w - x;
  if (y + rh > w->surf.h) rh = w->surf.h - y;
  if (rw <= 0 || rh <= 0) return NULL;

  BgiSaveArea* sp = (BgiSaveArea*)bgi_alloc(sys, (uint32_t)sizeof(BgiSaveArea));
  if (!sp) return NULL;
  memset(sp, 0, sizeof(*sp));

  sp->obj = obj;
  sp->x = (uint8_t)x;
  sp->y = (uint8_t)y;
  sp->w = (uint8_t)rw;
  sp->h = (uint8_t)rh;

  sp->bitmap = (uint8_t*)bgi_alloc(sys, (uint32_t)(rw * rh));
  if (!sp->bitmap) {
    bgi_free(sys, sp);
    return NULL;
  }

  return sp;
}

static void bgi_add_obj_to_list(BgiWorld* w, BgiObjSys* sys, BgiAniObj* obj, BgiObjList* list) {
  (void)w;
  BgiSaveArea* sp = bgi_get_savearea(w, sys, obj);
  if (!sp) return;

  // Link at head (AGI trick: easy restore order).
  sp->next = list->head;
  if (list->head) list->head->prev = sp;
  list->head = sp;
  if (!list->tail) list->tail = sp;
}

static int effective_y(BgiWorld* w, const BgiAniObj* obj) {
  // AGI effective y:
  // - if FIXEDPRI => y coordinate corresponding to pri band (approx)
  // - else obj->y
  if ((obj->control & BGI_OBJ_FIXEDPRI) == 0) return (int)obj->y;

  // Map priority band back to an approximate y coordinate.
  // Keep it simple: scan pri_tbl for first y matching obj->pri.
  for (int y = 0; y < (int)w->surf.h && y < (int)sizeof(w->pri_tbl); ++y) {
    if (w->pri_tbl[y] == obj->pri) return y;
  }
  return (int)obj->y;
}

void bgi_make_objlist(BgiWorld* w,
                      BgiObjSys* sys,
                      BgiAniObj* objs, int obj_count,
                      BgiSelectFn select, void* select_user,
                      BgiObjList* out_list) {
  if (!w || !sys || !objs || obj_count <= 0 || !select || !out_list) return;
  out_list->head = out_list->tail = NULL;

  // Build a list of candidates.
  enum { MAX_TMP = 256 };
  const int n = (obj_count > MAX_TMP) ? MAX_TMP : obj_count;

  const BgiAniObj* table[MAX_TMP];
  int ycoord[MAX_TMP];
  int count = 0;

  for (int i = 0; i < n; ++i) {
    if (select(&objs[i], select_user)) {
      table[count] = &objs[i];
      ycoord[count] = effective_y(w, &objs[i]);
      count++;
    }
  }

  // Simple selection sort by smallest effective y first.
  for (int added = 0; added < count; ++added) {
    int min_i = -1;
    int min_y = 1 << 30;
    for (int i = 0; i < count; ++i) {
      if (ycoord[i] < min_y) { min_y = ycoord[i]; min_i = i; }
    }
    if (min_i < 0) break;
    ycoord[min_i] = 1 << 30;

    // Cast away const because we store pointers to live objects
    bgi_add_obj_to_list(w, sys, (BgiAniObj*)table[min_i], out_list);
  }
}

void bgi_list_in_back(BgiWorld* w, BgiObjSys* sys, BgiObjList* list) {
  if (!w || !sys || !list) return;

  // Insert from tail to head (low priority/back -> high/front).
  for (BgiSaveArea* sp = list->tail; sp; sp = sp->prev) {
    bgi_save_back(w, sp);

    // In AGI, InsertObj expands cel into shadow.
    // In BGI, your game/editor typically already drew into shadow.
    // So here we only guarantee the dirty rect reaches the screen later.
    (void)sp;
  }
}

void bgi_list_to_screen(BgiWorld* w, BgiObjList* list) {
  if (!w || !list) return;
  for (BgiSaveArea* sp = list->head; sp; sp = sp->next) {
    if (sp->obj) bgi_obj_to_screen(w, sp->obj);
  }
}

bool bgi_is_updating_obj(const BgiAniObj* obj, void* user) {
  (void)user;
  return ((obj->control & (BGI_OBJ_UPDATE | BGI_OBJ_DRAWN)) == (BGI_OBJ_UPDATE | BGI_OBJ_DRAWN));
}

bool bgi_is_stopped_obj(const BgiAniObj* obj, void* user) {
  (void)user;
  return ((obj->control & (BGI_OBJ_UPDATE | BGI_OBJ_DRAWN)) == (BGI_OBJ_DRAWN));
}
