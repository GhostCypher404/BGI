// ============================================================================
// core/control.c — BangDev Control Layer (AGI-like) (C11)
// ============================================================================

#include "control.h"

void bgi_control_map_default_basement(BgiControlMap* m) {
  bgi_control_map_clear(m);

  // Movement (optional)
  bgi_control_bind_key(m, BGI_KEY_LEFT,  BGI_ACT_LEFT);
  bgi_control_bind_key(m, BGI_KEY_RIGHT, BGI_ACT_RIGHT);
  bgi_control_bind_key(m, BGI_KEY_UP,    BGI_ACT_UP);
  bgi_control_bind_key(m, BGI_KEY_DOWN,  BGI_ACT_DOWN);

  // Verbs
  bgi_control_bind_key(m, BGI_KEY_L,      BGI_ACT_LOOK);
  bgi_control_bind_key(m, BGI_KEY_E,      BGI_ACT_USE);
  bgi_control_bind_key(m, BGI_KEY_TAB,    BGI_ACT_OPEN);

  // UI
  bgi_control_bind_key(m, BGI_KEY_ESCAPE, BGI_ACT_CANCEL);
  bgi_control_bind_key(m, BGI_KEY_ENTER,  BGI_ACT_ACCEPT);
  bgi_control_bind_key(m, BGI_KEY_SPACE,  BGI_ACT_ACCEPT);

  // Optional pause
  bgi_control_bind_key(m, BGI_KEY_P,      BGI_ACT_PAUSE);
}

void bgi_control_update(BgiControl* out, const BgiControlMap* map, const BgiInput* in) {
  bgi_control_clear(out);
  if (!out || !map || !in) return;

  out->mouse_x = in->mouse_x;
  out->mouse_y = in->mouse_y;
  out->mods = in->mods;
  out->quit_requested = in->quit_requested;

  // Key -> Actions (OR merge)
  for (int k = 0; k < (int)BGI_KEY_COUNT; ++k) {
    const BgiAction act = (BgiAction)map->key_to_action[k];
    if ((uint32_t)act == (uint32_t)BGI_ACT_NONE || (uint32_t)act >= (uint32_t)BGI_ACT_COUNT) continue;

    if (in->key_down[k])     out->down[(int)act]     = 1;
    if (in->key_pressed[k])  out->pressed[(int)act]  = 1;
    if (in->key_released[k]) out->released[(int)act] = 1;
  }

  // Mouse -> Actions
  out->down[(int)BGI_ACT_CLICK_LEFT]     = in->mouse_down[BGI_MOUSE_LEFT];
  out->pressed[(int)BGI_ACT_CLICK_LEFT]  = in->mouse_pressed[BGI_MOUSE_LEFT];
  out->released[(int)BGI_ACT_CLICK_LEFT] = in->mouse_released[BGI_MOUSE_LEFT];

  out->down[(int)BGI_ACT_CLICK_RIGHT]     = in->mouse_down[BGI_MOUSE_RIGHT];
  out->pressed[(int)BGI_ACT_CLICK_RIGHT]  = in->mouse_pressed[BGI_MOUSE_RIGHT];
  out->released[(int)BGI_ACT_CLICK_RIGHT] = in->mouse_released[BGI_MOUSE_RIGHT];
}
