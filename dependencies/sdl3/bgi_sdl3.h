// ============================================================================
// backends/bgi_sdl3.h — BangDev SDL3 Backend (platform layer)
// ----------------------------------------------------------------------------
// Purpose:
//   - Create resizable window + renderer + streaming texture
//   - Poll SDL events and fill backend-agnostic input snapshot (BgiInput)
//   - Present ARGB8888 framebuffer (CPU) to the screen (letterboxed)
//   - Provide fullscreen toggle + draw-rect query for correct mouse mapping
//
// Rules:
//   - This backend MUST NOT include ironplate/toolbox.
//   - Apps and modes must NOT touch SDL_* types.
//   - Input ABI is defined by include/bgi/joystick.h (single source of truth).
// ============================================================================

#ifndef BGI_SDL3_H
#define BGI_SDL3_H

#include <stdint.h>
#include <stdbool.h>

#include "core/joystick.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct BgiSDL3 {
  // Opaque pointers (SDL types live only in .c)
  void* window;
  void* renderer;
  void* texture;

  // Logical framebuffer size (fixed)
  int fb_w, fb_h;

  // Current window size (pixels)
  int win_w, win_h;

  // Where the framebuffer is drawn inside the window (letterbox rect)
  int draw_x, draw_y, draw_w, draw_h;

  bool fullscreen;

  uint64_t ticks_last;
} BgiSDL3;

// Init + shutdown
bool bgi_sdl3_init(BgiSDL3* b, const char* title, int fb_w, int fb_h);
void bgi_sdl3_shutdown(BgiSDL3* b);

// Per-frame input poll (fills BgiInput; resets pressed/released/text/wheel each call)
void bgi_sdl3_poll(BgiSDL3* b, BgiInput* in);

// Timing helper (dt in ms since last dt_ms call)
uint32_t bgi_sdl3_dt_ms(BgiSDL3* b);

// Present ARGB8888 framebuffer (fb_w*fb_h pixels) to window (letterboxed)
void bgi_sdl3_present(BgiSDL3* b, const uint32_t* argb_pixels);

// Optional helpers
void bgi_sdl3_toggle_fullscreen(BgiSDL3* b);
void bgi_sdl3_get_draw_rect(const BgiSDL3* b, int* x, int* y, int* w, int* h);

#ifdef __cplusplus
}
#endif

#endif // BGI_SDL3_H
