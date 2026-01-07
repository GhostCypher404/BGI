// ============================================================================
// include/bgi/joystick.h — BGI Generic Input Snapshot (engine-level ABI)
// ----------------------------------------------------------------------------
// USER MANUAL
//   This header defines the backend-agnostic input snapshot for ONE frame.
//
//   Backend responsibilities:
//     - Fill BgiInput every frame.
//     - Maintain *_down, and compute *_pressed/_released edges.
//     - Append UTF-8 bytes into text[] (null-terminated).
//
//   App/editor responsibilities:
//     - Treat this as immutable input for the frame.
//     - Never rely on backend-specific keycodes.
//
// ABI RULES
//   - Enums are append-only (never reorder).
//   - Struct fields are append-only (prefer reserved padding).
//   - Use u8 arrays (0/1), not C bool, for stable FFI.
//
// ============================================================================

#ifndef BGI_JOYSTICK_H
#define BGI_JOYSTICK_H

#include <stdint.h>
#include <string.h>

//------------------------------------------------------------------------------
// [Key enum] — append-only
//------------------------------------------------------------------------------
typedef enum BgiKey {
  // Navigation
  BGI_KEY_LEFT = 0,
  BGI_KEY_RIGHT,
  BGI_KEY_UP,
  BGI_KEY_DOWN,

  // UI
  BGI_KEY_TAB,
  BGI_KEY_SPACE,
  BGI_KEY_ESCAPE,
  BGI_KEY_ENTER,
  BGI_KEY_BACKSPACE,
  BGI_KEY_DELETE,

  // Modifiers
  BGI_KEY_SHIFT,
  BGI_KEY_CTRL,
  BGI_KEY_ALT,
  BGI_KEY_SUPER,

  // Letters
  BGI_KEY_A,
  BGI_KEY_B,
  BGI_KEY_C,
  BGI_KEY_D,
  BGI_KEY_E,
  BGI_KEY_F,
  BGI_KEY_G,
  BGI_KEY_H,
  BGI_KEY_I,
  BGI_KEY_J,
  BGI_KEY_K,
  BGI_KEY_L,
  BGI_KEY_M,
  BGI_KEY_N,
  BGI_KEY_O,
  BGI_KEY_P,
  BGI_KEY_Q,
  BGI_KEY_R,
  BGI_KEY_S,
  BGI_KEY_T,
  BGI_KEY_U,
  BGI_KEY_V,
  BGI_KEY_W,
  BGI_KEY_X,
  BGI_KEY_Y,
  BGI_KEY_Z,

  // Digits
  BGI_KEY_0,
  BGI_KEY_1,
  BGI_KEY_2,
  BGI_KEY_3,
  BGI_KEY_4,
  BGI_KEY_5,
  BGI_KEY_6,
  BGI_KEY_7,
  BGI_KEY_8,
  BGI_KEY_9,

  // Function keys (limited set)
  BGI_KEY_F1,
  BGI_KEY_F2,
  BGI_KEY_F3,
  BGI_KEY_F4,
  BGI_KEY_F5,
  BGI_KEY_F6,
  BGI_KEY_F7,
  BGI_KEY_F8,
  BGI_KEY_F9,
  BGI_KEY_F10,
  BGI_KEY_F11,
  BGI_KEY_F12,

  BGI_KEY_COUNT
} BgiKey;

typedef enum BgiMouseButton {
  BGI_MOUSE_LEFT = 0,
  BGI_MOUSE_MIDDLE,
  BGI_MOUSE_RIGHT,
  BGI_MOUSE_X1,
  BGI_MOUSE_X2,
  BGI_MOUSE_COUNT
} BgiMouseButton;

typedef enum BgiMods {
  BGI_MOD_SHIFT = 1u << 0,
  BGI_MOD_CTRL  = 1u << 1,
  BGI_MOD_ALT   = 1u << 2,
  BGI_MOD_SUPER = 1u << 3
} BgiMods;

//------------------------------------------------------------------------------
// [Snapshot]
//------------------------------------------------------------------------------
typedef struct BgiInput {
  uint8_t key_down[BGI_KEY_COUNT];
  uint8_t key_pressed[BGI_KEY_COUNT];
  uint8_t key_released[BGI_KEY_COUNT];

  int32_t mouse_x, mouse_y;
  int32_t mouse_dx, mouse_dy;

  uint8_t mouse_down[BGI_MOUSE_COUNT];
  uint8_t mouse_pressed[BGI_MOUSE_COUNT];
  uint8_t mouse_released[BGI_MOUSE_COUNT];

  int32_t wheel_x, wheel_y;
  uint32_t mods;

  // UTF-8 input for the frame. Backend must keep it null-terminated.
  char    text[128];
  int32_t text_len;

  uint8_t quit_requested;
  uint8_t _pad[3];
  // Reserved fields for future expansion (ABI stability). Always zero-init.
  uint32_t _reserved_u32[4];
} BgiInput;

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------
static inline void bgi_input_clear(BgiInput* in){
  if (!in) return;
  memset(in, 0, sizeof(*in));
}

static inline uint8_t bgi_key(const BgiInput* in, BgiKey k){
  return (in && (uint32_t)k < (uint32_t)BGI_KEY_COUNT) ? in->key_down[(int)k] : 0;
}
static inline uint8_t bgi_key_pressed(const BgiInput* in, BgiKey k){
  return (in && (uint32_t)k < (uint32_t)BGI_KEY_COUNT) ? in->key_pressed[(int)k] : 0;
}
static inline uint8_t bgi_key_released(const BgiInput* in, BgiKey k){
  return (in && (uint32_t)k < (uint32_t)BGI_KEY_COUNT) ? in->key_released[(int)k] : 0;
}

static inline uint8_t bgi_mouse(const BgiInput* in, BgiMouseButton b){
  return (in && (uint32_t)b < (uint32_t)BGI_MOUSE_COUNT) ? in->mouse_down[(int)b] : 0;
}
static inline uint8_t bgi_mouse_pressed(const BgiInput* in, BgiMouseButton b){
  return (in && (uint32_t)b < (uint32_t)BGI_MOUSE_COUNT) ? in->mouse_pressed[(int)b] : 0;
}
static inline uint8_t bgi_mouse_released(const BgiInput* in, BgiMouseButton b){
  return (in && (uint32_t)b < (uint32_t)BGI_MOUSE_COUNT) ? in->mouse_released[(int)b] : 0;
}

// Modifier state helpers (layout-independent).
static inline uint8_t bgi_mod_ctrl(const BgiInput* in){
  return (in && (in->mods & BGI_MOD_CTRL)) ? (uint8_t)1 : (uint8_t)0;
}
static inline uint8_t bgi_mod_shift(const BgiInput* in){
  return (in && (in->mods & BGI_MOD_SHIFT)) ? (uint8_t)1 : (uint8_t)0;
}
static inline uint8_t bgi_mod_alt(const BgiInput* in){
  return (in && (in->mods & BGI_MOD_ALT)) ? (uint8_t)1 : (uint8_t)0;
}
static inline uint8_t bgi_mod_super(const BgiInput* in){
  return (in && (in->mods & BGI_MOD_SUPER)) ? (uint8_t)1 : (uint8_t)0;
}

// Backend-side helper: append bytes into text buffer safely.
static inline void bgi_text_append_bytes(BgiInput* in, const char* bytes, int32_t n){
  if (!in || !bytes || n <= 0) return;

  int32_t cap = (int32_t)(sizeof(in->text));
  if (in->text_len < 0) in->text_len = 0;
  if (in->text_len >= cap) in->text_len = cap - 1;

  int32_t room = (cap - 1) - in->text_len;
  if (room <= 0) { in->text[cap - 1] = 0; return; }

  if (n > room) n = room;
  memcpy(in->text + in->text_len, bytes, (size_t)n);
  in->text_len += n;
  in->text[in->text_len] = 0;
}

#endif // BGI_JOYSTICK_H
