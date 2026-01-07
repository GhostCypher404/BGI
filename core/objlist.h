// ============================================================================
// core/objlist.h — BGI SaveAreas + Object Lists (AGI-inspired)
// ----------------------------------------------------------------------------
// AGI used doubly-linked lists of background save areas:
// - Objects are inserted back-to-front (low priority -> high priority)
// - SaveAreas are linked so restoration can occur in the correct order
//
// In BGI, we keep the design but make allocation strategy pluggable.
// Default implementation uses malloc/free (simple + portable).
// ============================================================================

#ifndef BGI_OBJLIST_H
#define BGI_OBJLIST_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

struct BgiAniObj;
struct BgiWorld;

typedef struct BgiSaveArea {
  struct BgiSaveArea* next;
  struct BgiSaveArea* prev;

  struct BgiAniObj* obj;

  // Rect in pixel coords (top-left)
  uint8_t x;
  uint8_t y;
  uint8_t w;
  uint8_t h;

  // Saved pixels (packed BgiPix bytes, row-major, w*h)
  uint8_t* bitmap;
} BgiSaveArea;

typedef struct BgiObjList {
  BgiSaveArea* head;
  BgiSaveArea* tail;
} BgiObjList;

// Alloc/free hooks (optional). If NULL => malloc/free
typedef void* (*BgiAllocFn)(void* user, uint32_t size);
typedef void  (*BgiFreeFn)(void* user, void* ptr);

typedef struct BgiMemOps {
  BgiAllocFn alloc;
  BgiFreeFn  free;
  void* user;
} BgiMemOps;

typedef struct BgiObjSys {
  BgiObjList updating;
  BgiObjList stopped;
  BgiMemOps mem;
} BgiObjSys;

// Initialize object system (lists empty).
void bgi_objsys_init(BgiObjSys* sys, BgiMemOps mem);

// Free all saveareas in both lists.
void bgi_objsys_free_all(BgiObjSys* sys);

// Restore backgrounds in list order (head->tail), then free list.
void bgi_restore_objlist(struct BgiWorld* w, BgiObjSys* sys, BgiObjList* list);

// Build a list from a set of objects (caller provides array and selection filter).
typedef bool (*BgiSelectFn)(const struct BgiAniObj* obj, void* user);

// Creates list with selected objects, sorted by "effective y"
// (y if not FIXEDPRI, else y derived from priority band).
void bgi_make_objlist(struct BgiWorld* w,
                      BgiObjSys* sys,
                      struct BgiAniObj* objs, int obj_count,
                      BgiSelectFn select, void* select_user,
                      BgiObjList* out_list);

// Insert list into background: iterate tail->prev, save back then insert obj.
void bgi_list_in_back(struct BgiWorld* w, BgiObjSys* sys, BgiObjList* list);

// Copy list objects to screen (calls bgi_obj_to_screen for each).
void bgi_list_to_screen(struct BgiWorld* w, BgiObjList* list);

// Helpers for "classic AGI behavior":
bool bgi_is_updating_obj(const struct BgiAniObj* obj, void* user);
bool bgi_is_stopped_obj(const struct BgiAniObj* obj, void* user);

#ifdef __cplusplus
}
#endif

#endif // BGI_OBJLIST_H
