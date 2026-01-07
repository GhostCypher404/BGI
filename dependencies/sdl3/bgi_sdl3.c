// ============================================================================
// backends/bgi_sdl3.c — BangDev SDL3 Backend implementation
// ----------------------------------------------------------------------------
// Fills BgiInput (include/bgi/joystick.h) from SDL3 events.
// Presents an ARGB8888 CPU framebuffer to a streaming texture.
// Handles window resize + letterboxing + correct mouse mapping.
// ============================================================================

#include "bgi_sdl3.h"

#include <string.h>
#include <stdio.h>

#include <SDL3/SDL.h>

// ------------------------------------------------------------
// Helpers: frame-edge reset (pressed/released/text/wheel/deltas)
// ------------------------------------------------------------

static void bgi_input_reset_frame_edges(BgiInput* in) {
  if (!in) return;

  memset(in->key_pressed,    0, sizeof(in->key_pressed));
  memset(in->key_released,   0, sizeof(in->key_released));
  memset(in->mouse_pressed,  0, sizeof(in->mouse_pressed));
  memset(in->mouse_released, 0, sizeof(in->mouse_released));

  in->wheel_x = 0;
  in->wheel_y = 0;

  in->mouse_dx = 0;
  in->mouse_dy = 0;

  in->mods = 0;

  in->text[0] = 0;
  in->text_len = 0;

  in->quit_requested = false;
}

// ------------------------------------------------------------
// Helpers: mods
// ------------------------------------------------------------

static uint32_t bgi_mods_from_sdl(SDL_Keymod sdl_mods) {
  uint32_t m = 0;
  if (sdl_mods & SDL_KMOD_SHIFT) m |= BGI_MOD_SHIFT;
  if (sdl_mods & SDL_KMOD_CTRL)  m |= BGI_MOD_CTRL;
  if (sdl_mods & SDL_KMOD_ALT)   m |= BGI_MOD_ALT;
  if (sdl_mods & SDL_KMOD_GUI)   m |= BGI_MOD_SUPER;
  return m;
}

// ------------------------------------------------------------
// Helpers: key mapping (SDL_Keycode -> BgiKey)
// ------------------------------------------------------------

static int bgi_map_sdl_key(SDL_Keycode key) {
  switch (key) {
    case SDLK_LEFT:   return (int)BGI_KEY_LEFT;
    case SDLK_RIGHT:  return (int)BGI_KEY_RIGHT;
    case SDLK_UP:     return (int)BGI_KEY_UP;
    case SDLK_DOWN:   return (int)BGI_KEY_DOWN;

    case SDLK_TAB:    return (int)BGI_KEY_TAB;
    case SDLK_SPACE:  return (int)BGI_KEY_SPACE;
    case SDLK_ESCAPE: return (int)BGI_KEY_ESCAPE;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
      return (int)BGI_KEY_ENTER;

    case SDLK_LSHIFT:
    case SDLK_RSHIFT: return (int)BGI_KEY_SHIFT;

    case SDLK_LCTRL:
    case SDLK_RCTRL:  return (int)BGI_KEY_CTRL;

    case SDLK_LALT:
    case SDLK_RALT:   return (int)BGI_KEY_ALT;

    case SDLK_LGUI:
    case SDLK_RGUI:   return (int)BGI_KEY_SUPER;

    // Editor hotkeys
    case SDLK_Z:      return (int)BGI_KEY_Z;
    case SDLK_Y:      return (int)BGI_KEY_Y;

    case SDLK_B:      return (int)BGI_KEY_B;
    case SDLK_L:      return (int)BGI_KEY_L;
    case SDLK_R:      return (int)BGI_KEY_R;
    case SDLK_F:      return (int)BGI_KEY_F;
    case SDLK_I:      return (int)BGI_KEY_I;
    case SDLK_P:      return (int)BGI_KEY_P;

    case SDLK_1:      return (int)BGI_KEY_1;
    case SDLK_2:      return (int)BGI_KEY_2;
    case SDLK_3:      return (int)BGI_KEY_3;

    // Optional fullscreen hotkey (F11)
    case SDLK_F11:    return (int)BGI_KEY_F11;

    default: return -1;
  }
}

// ------------------------------------------------------------
// Helpers: mouse mapping
// ------------------------------------------------------------

static int bgi_map_sdl_mouse_button(uint8_t b) {
  switch (b) {
    case SDL_BUTTON_LEFT:   return (int)BGI_MOUSE_LEFT;
    case SDL_BUTTON_MIDDLE: return (int)BGI_MOUSE_MIDDLE;
    case SDL_BUTTON_RIGHT:  return (int)BGI_MOUSE_RIGHT;
#ifdef SDL_BUTTON_X1
    case SDL_BUTTON_X1:     return (int)BGI_MOUSE_X1;
#endif
#ifdef SDL_BUTTON_X2
    case SDL_BUTTON_X2:     return (int)BGI_MOUSE_X2;
#endif
    default: return -1;
  }
}

// ------------------------------------------------------------
// Letterbox: compute draw rect (integer scale if possible)
// ------------------------------------------------------------

static void bgi_compute_draw_rect(BgiSDL3* b) {
  if (!b) return;
  int ww = (b->win_w > 0) ? b->win_w : (b->fb_w * 2);
  int wh = (b->win_h > 0) ? b->win_h : (b->fb_h * 2);

  // Integer scaling (pixel perfect), fallback to 1
  int sx = ww / b->fb_w;
  int sy = wh / b->fb_h;
  int s = (sx < sy) ? sx : sy;
  if (s < 1) s = 1;

  b->draw_w = b->fb_w * s;
  b->draw_h = b->fb_h * s;
  b->draw_x = (ww - b->draw_w) / 2;
  b->draw_y = (wh - b->draw_h) / 2;
}

// Map window mouse coords -> framebuffer coords (clamped)
static void bgi_map_mouse_to_fb(const BgiSDL3* b, int win_x, int win_y, int* out_fb_x, int* out_fb_y) {
  if (!b || !out_fb_x || !out_fb_y) return;

  int lx = win_x - b->draw_x;
  int ly = win_y - b->draw_y;

  // Outside the drawn area: keep coords but clamp to edges
  if (b->draw_w <= 0 || b->draw_h <= 0) {
    *out_fb_x = win_x;
    *out_fb_y = win_y;
    return;
  }

  if (lx < 0) lx = 0;
  if (ly < 0) ly = 0;
  if (lx >= b->draw_w) lx = b->draw_w - 1;
  if (ly >= b->draw_h) ly = b->draw_h - 1;

  int fb_x = (lx * b->fb_w) / b->draw_w;
  int fb_y = (ly * b->fb_h) / b->draw_h;

  if (fb_x < 0) fb_x = 0;
  if (fb_y < 0) fb_y = 0;
  if (fb_x >= b->fb_w) fb_x = b->fb_w - 1;
  if (fb_y >= b->fb_h) fb_y = b->fb_h - 1;

  *out_fb_x = fb_x;
  *out_fb_y = fb_y;
}

// ------------------------------------------------------------
// Backend lifecycle
// ------------------------------------------------------------

bool bgi_sdl3_init(BgiSDL3* b, const char* title, int fb_w, int fb_h) {
  if (!b) return false;
  memset(b, 0, sizeof(*b));

  b->fb_w = fb_w;
  b->fb_h = fb_h;

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    printf("SDL_Init failed: %s\n", SDL_GetError());
    return false;
  }

  // Start with a sensible default window size (2x)
  int start_w = fb_w * 2;
  int start_h = fb_h * 2;

  SDL_Window* win = SDL_CreateWindow(title, start_w, start_h, SDL_WINDOW_RESIZABLE);
  if (!win) {
    printf("SDL_CreateWindow failed: %s\n", SDL_GetError());
    SDL_Quit();
    return false;
  }

  SDL_Renderer* ren = SDL_CreateRenderer(win, NULL);
  if (!ren) {
    printf("SDL_CreateRenderer failed: %s\n", SDL_GetError());
    SDL_DestroyWindow(win);
    SDL_Quit();
    return false;
  }

  SDL_Texture* tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, fb_w, fb_h);
  if (!tex) {
    printf("SDL_CreateTexture failed: %s\n", SDL_GetError());
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return false;
  }

  b->window   = (void*)win;
  b->renderer = (void*)ren;
  b->texture  = (void*)tex;

  b->ticks_last = SDL_GetTicks();

  SDL_GetWindowSize(win, &b->win_w, &b->win_h);
  bgi_compute_draw_rect(b);

  return true;
}

void bgi_sdl3_shutdown(BgiSDL3* b) {
  if (!b) return;

  SDL_Texture*  tex = (SDL_Texture*)b->texture;
  SDL_Renderer* ren = (SDL_Renderer*)b->renderer;
  SDL_Window*   win = (SDL_Window*)b->window;

  if (tex) SDL_DestroyTexture(tex);
  if (ren) SDL_DestroyRenderer(ren);
  if (win) SDL_DestroyWindow(win);

  SDL_Quit();

  b->window = NULL;
  b->renderer = NULL;
  b->texture = NULL;
}

// ------------------------------------------------------------
// Fullscreen toggle (SDL3 uses bool)
// ------------------------------------------------------------

void bgi_sdl3_toggle_fullscreen(BgiSDL3* b) {
  if (!b || !b->window) return;
  SDL_Window* win = (SDL_Window*)b->window;

  b->fullscreen = !b->fullscreen;
  SDL_SetWindowFullscreen(win, b->fullscreen);

  SDL_GetWindowSize(win, &b->win_w, &b->win_h);
  bgi_compute_draw_rect(b);
}

void bgi_sdl3_get_draw_rect(const BgiSDL3* b, int* x, int* y, int* w, int* h) {
  if (!b) return;
  if (x) *x = b->draw_x;
  if (y) *y = b->draw_y;
  if (w) *w = b->draw_w;
  if (h) *h = b->draw_h;
}

// ------------------------------------------------------------
// Poll events -> fill BgiInput
// ------------------------------------------------------------

void bgi_sdl3_poll(BgiSDL3* b, BgiInput* in) {
  if (!b || !in) return;

  bool prev_key_down[BGI_KEY_COUNT];
  bool prev_mouse_down[BGI_MOUSE_COUNT];
  memcpy(prev_key_down,   in->key_down,   sizeof(prev_key_down));
  memcpy(prev_mouse_down, in->mouse_down, sizeof(prev_mouse_down));

  int prev_mx = in->mouse_x;
  int prev_my = in->mouse_y;

  bgi_input_reset_frame_edges(in);

  memcpy(in->key_down,   prev_key_down,   sizeof(prev_key_down));
  memcpy(in->mouse_down, prev_mouse_down, sizeof(prev_mouse_down));

  // Keep previous mapped coords for delta accumulation
  in->mouse_x = prev_mx;
  in->mouse_y = prev_my;

  SDL_Event e;
  while (SDL_PollEvent(&e)) {
    in->mods = bgi_mods_from_sdl(SDL_GetModState());

    if (e.type == SDL_EVENT_QUIT) {
      in->quit_requested = true;
      continue;
    }

    if (e.type == SDL_EVENT_WINDOW_RESIZED) {
      SDL_Window* win = (SDL_Window*)b->window;
      if (win) SDL_GetWindowSize(win, &b->win_w, &b->win_h);
      bgi_compute_draw_rect(b);
      continue;
    }

    if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) {
      const int k = bgi_map_sdl_key(e.key.key);
      if (k >= 0 && k < (int)BGI_KEY_COUNT) {
        const bool down = (e.type == SDL_EVENT_KEY_DOWN);

        if (down && !in->key_down[k]) in->key_pressed[k] = true;
        if (!down && in->key_down[k]) in->key_released[k] = true;

        in->key_down[k] = down;

        if (k == (int)BGI_KEY_SHIFT) in->mods = down ? (in->mods | BGI_MOD_SHIFT) : (in->mods & ~BGI_MOD_SHIFT);
        if (k == (int)BGI_KEY_CTRL)  in->mods = down ? (in->mods | BGI_MOD_CTRL)  : (in->mods & ~BGI_MOD_CTRL);
        if (k == (int)BGI_KEY_ALT)   in->mods = down ? (in->mods | BGI_MOD_ALT)   : (in->mods & ~BGI_MOD_ALT);
        if (k == (int)BGI_KEY_SUPER) in->mods = down ? (in->mods | BGI_MOD_SUPER) : (in->mods & ~BGI_MOD_SUPER);

        // Backend-side fullscreen convenience (F11)
        if (down && k == (int)BGI_KEY_F11) {
          bgi_sdl3_toggle_fullscreen(b);
        }
      }
      continue;
    }

    if (e.type == SDL_EVENT_MOUSE_MOTION) {
      int fb_x = 0, fb_y = 0;
      bgi_map_mouse_to_fb(b, (int)e.motion.x, (int)e.motion.y, &fb_x, &fb_y);

      in->mouse_dx += (fb_x - in->mouse_x);
      in->mouse_dy += (fb_y - in->mouse_y);

      in->mouse_x = fb_x;
      in->mouse_y = fb_y;
      continue;
    }

    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) {
      const int mb = bgi_map_sdl_mouse_button(e.button.button);
      if (mb >= 0 && mb < (int)BGI_MOUSE_COUNT) {
        const bool down = (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN);

        if (down && !in->mouse_down[mb]) in->mouse_pressed[mb] = true;
        if (!down && in->mouse_down[mb]) in->mouse_released[mb] = true;

        in->mouse_down[mb] = down;
      }
      continue;
    }

    if (e.type == SDL_EVENT_MOUSE_WHEEL) {
      const float wx = e.wheel.x;
      const float wy = e.wheel.y;

      if (wx > 0.0f) in->wheel_x += 1;
      else if (wx < 0.0f) in->wheel_x -= 1;

      if (wy > 0.0f) in->wheel_y += 1;
      else if (wy < 0.0f) in->wheel_y -= 1;

      continue;
    }

    if (e.type == SDL_EVENT_TEXT_INPUT) {
      const char* t = e.text.text;
      if (t && *t) {
        const int cap = (int)sizeof(in->text) - 1;
        while (*t && in->text_len < cap) {
          in->text[in->text_len++] = *t++;
        }
        in->text[in->text_len] = 0;
      }
      continue;
    }
  }

  if (in->key_down[BGI_KEY_SHIFT]) in->mods |= BGI_MOD_SHIFT;
  if (in->key_down[BGI_KEY_CTRL])  in->mods |= BGI_MOD_CTRL;
  if (in->key_down[BGI_KEY_ALT])   in->mods |= BGI_MOD_ALT;
  if (in->key_down[BGI_KEY_SUPER]) in->mods |= BGI_MOD_SUPER;
}

// ------------------------------------------------------------
// Timing
// ------------------------------------------------------------

uint32_t bgi_sdl3_dt_ms(BgiSDL3* b) {
  if (!b) return 0;
  uint64_t now = SDL_GetTicks();
  uint64_t dt = now - b->ticks_last;
  b->ticks_last = now;
  if (dt > 0xFFFFFFFFu) dt = 0xFFFFFFFFu;
  return (uint32_t)dt;
}

// ------------------------------------------------------------
// Present
// ------------------------------------------------------------

void bgi_sdl3_present(BgiSDL3* b, const uint32_t* argb_pixels) {
  if (!b || !argb_pixels) return;

  SDL_Renderer* ren = (SDL_Renderer*)b->renderer;
  SDL_Texture*  tex = (SDL_Texture*)b->texture;
  SDL_Window*   win = (SDL_Window*)b->window;
  if (!ren || !tex || !win) return;

  void* px = NULL;
  int pitch = 0;

  if (SDL_LockTexture(tex, NULL, &px, &pitch)) {
    const int expected = b->fb_w * 4;

    if (pitch == expected) {
      memcpy(px, argb_pixels, (size_t)b->fb_w * (size_t)b->fb_h * 4u);
    } else {
      const uint8_t* src = (const uint8_t*)argb_pixels;
      uint8_t* dst = (uint8_t*)px;
      for (int y = 0; y < b->fb_h; y++) {
        memcpy(dst + (size_t)y * (size_t)pitch,
               src + (size_t)y * (size_t)expected,
               (size_t)expected);
      }
    }
    SDL_UnlockTexture(tex);
  }

  // Keep draw rect fresh (in case platform didn't emit resize event)
  SDL_GetWindowSize(win, &b->win_w, &b->win_h);
  bgi_compute_draw_rect(b);

  SDL_FRect dst;
  dst.x = (float)b->draw_x;
  dst.y = (float)b->draw_y;
  dst.w = (float)b->draw_w;
  dst.h = (float)b->draw_h;

  SDL_RenderClear(ren);
  SDL_RenderTexture(ren, tex, NULL, &dst);
  SDL_RenderPresent(ren);
}
