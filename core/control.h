// ============================================================================
// core/control.h — BangDev Control Layer (AGI-like) (C11)
// ----------------------------------------------------------------------------
// Converts raw input snapshot (BgiInput) into semantic game actions.
//
// Think of this as the AGI CONTROL.C equivalent:
// - joystick.h  => raw snapshot (keys/mouse)
// - control.*   => "what does this mean for the game?" (actions)
//
// ABI RULES
// - Enums are append-only (never reorder).
// - Struct fields are append-only.
// ============================================================================

#ifndef BGI_CONTROL_H
#define BGI_CONTROL_H

#include <stdint.h>
#include <string.h>
#include "joystick.h"

#ifdef __cplusplus
extern "C" {
#endif

// Append-only action enum.
// IMPORTANT: keep in sync with Lua constants if you mirror these there.
typedef enum BgiAction {
  BGI_ACT_NONE = 0,

  // Movement (optional for point&click, but handy)
  BGI_ACT_LEFT,
  BGI_ACT_RIGHT,
  BGI_ACT_UP,
  BGI_ACT_DOWN,

  // UI / Adventure verbs
  BGI_ACT_LOOK,      // e.g. L
  BGI_ACT_USE,       // e.g. E
  BGI_ACT_OPEN,      // e.g. TAB (computer mode)
  BGI_ACT_CANCEL,    // ESC
  BGI_ACT_ACCEPT,    // ENTER/SPACE
  BGI_ACT_PAUSE,     // P (optional)

  // Mouse
  BGI_ACT_CLICK_LEFT,
  BGI_ACT_CLICK_RIGHT,

  BGI_ACT_COUNT
} BgiAction;

typedef struct BgiControl {
  uint8_t down[BGI_ACT_COUNT];
  uint8_t pressed[BGI_ACT_COUNT];
  uint8_t released[BGI_ACT_COUNT];

  int32_t mouse_x, mouse_y;
  uint32_t mods;
  uint8_t quit_requested;
  uint8_t _pad[3];
} BgiControl;

typedef struct BgiControlMap {
  // Key -> action mapping. 0 means unmapped.
  // Stored as u16 so it's stable and compact.
  uint16_t key_to_action[BGI_KEY_COUNT];
} BgiControlMap;

static inline void bgi_control_clear(BgiControl* c) {
  if (!c) return;
  memset(c, 0, sizeof(*c));
}

static inline void bgi_control_map_clear(BgiControlMap* m) {
  if (!m) return;
  memset(m, 0, sizeof(*m));
}

static inline void bgi_control_bind_key(BgiControlMap* m, BgiKey key, BgiAction act) {
  if (!m) return;
  if ((uint32_t)key >= (uint32_t)BGI_KEY_COUNT) return;
  if ((uint32_t)act >= (uint32_t)BGI_ACT_COUNT) act = BGI_ACT_NONE;
  m->key_to_action[(int)key] = (uint16_t)act;
}

// Default bindings for your "Basement 1993" prototype.
void bgi_control_map_default_basement(BgiControlMap* m);

// Produce semantic control state for this frame.
void bgi_control_update(BgiControl* out, const BgiControlMap* map, const BgiInput* in);

#ifdef __cplusplus
}
#endif

#endif // BGI_CONTROL_H
