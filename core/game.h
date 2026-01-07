// ============================================================================
// core/game.h — AGI-inspired global ABI (vars/flags + limits + screen hints)
// ----------------------------------------------------------------------------
// This header defines the shared "world contract" for the runtime:
// - var[]  : 256 byte variables (classic AGI shape)
// - flag[] : 256 byte flags      (classic AGI shape)
//
// Rules:
// - Keep indices stable once you start shipping content.
// - Prefer enums for readability.
// - Do NOT redefine C std macros (NULL, true/false, etc.).
// ============================================================================

#ifndef BGI_GAME_H
#define BGI_GAME_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// ----------------------------------------------------------------------------
// Sizes / limits (classic AGI shape)
// ----------------------------------------------------------------------------

enum {
  BGI_NUM_VARS  = 256,
  BGI_NUM_FLAGS = 256,
};

// Optional engine limits (keep small until you need more)
enum {
  BGI_MAX_WORDS     = 10,
  BGI_MAX_INPUT     = 40,
  BGI_NUM_STRINGS   = 12,
  BGI_STRING_LEN    = 40,
};

// ----------------------------------------------------------------------------
// Screen hints (do NOT hardcode these as your real resolution)
// ----------------------------------------------------------------------------
// AGI historically used a 160x168-ish playfield with horizon at y=36.
// In this repo, the host/runtime can run at any framebuffer size (e.g. 320x200).
// These are "semantic" values you may use if you want AGI-like behavior.

enum {
  BGI_AGI_BASE_W = 160,
  BGI_AGI_BASE_H = 168,
  BGI_AGI_HORIZON_Y = 36,
};

// ----------------------------------------------------------------------------
// Vars (byte values): classic AGI names (kept for readability)
// ----------------------------------------------------------------------------
// NOTE: These are indices into runtime->var[] (uint8_t var[256]).

typedef enum BgiVar {
  BGI_VAR_CURROOM        = 0,   // current.room
  BGI_VAR_PREVROOM       = 1,   // previous.room
  BGI_VAR_EGOEDGE        = 2,   // edge.ego.hit
  BGI_VAR_SCORE          = 3,   // score
  BGI_VAR_OBJHIT         = 4,   // obj.hit.edge
  BGI_VAR_OBJEDGE        = 5,   // edge.obj.hit
  BGI_VAR_EGODIR         = 6,   // ego direction (0 = stopped)
  BGI_VAR_MAXSCORE       = 7,   // maximum score
  BGI_VAR_MEMLEFT        = 8,   // (legacy) remaining heap pages
  BGI_VAR_UNKNOWN_WORD   = 9,   // unknown word index
  BGI_VAR_ANIM_INT       = 10,  // animation interval / tick (legacy)
  BGI_VAR_SECONDS        = 11,
  BGI_VAR_MINUTES        = 12,
  BGI_VAR_HOURS          = 13,
  BGI_VAR_DAYS           = 14,
  BGI_VAR_DBL_CLK_DELAY  = 15,
  BGI_VAR_CURRENT_EGO    = 16,
  BGI_VAR_ERROR_NUM      = 17,
  BGI_VAR_ERROR_PARAM    = 18,
  BGI_VAR_LAST_CHAR      = 19,
  BGI_VAR_MACHINE_TYPE   = 20,
  BGI_VAR_PRINT_TIMEOUT  = 21,
  BGI_VAR_NUM_VOICES     = 22,
  BGI_VAR_ATTENUATION    = 23,
  BGI_VAR_INPUTLEN       = 24,
  BGI_VAR_SELECTED_OBJ   = 25,
  BGI_VAR_MONITOR_TYPE   = 26,
  BGI_VAR_HORIZON        = 27,
} BgiVar;

// ----------------------------------------------------------------------------
// Flags (0/1): classic AGI names (kept for readability)
// ----------------------------------------------------------------------------
// NOTE: These are indices into runtime->flag[] (uint8_t flag[256]).

typedef enum BgiFlag {
  BGI_FLAG_ONWATER        = 0,   // on.water
  BGI_FLAG_SEE_EGO        = 1,   // can we see ego?
  BGI_FLAG_INPUT          = 2,   // have.input
  BGI_FLAG_HITSPEC        = 3,   // hit.special
  BGI_FLAG_HADMATCH       = 4,   // had a word match
  BGI_FLAG_INITLOGS       = 5,   // signal to init logics
  BGI_FLAG_RESTART        = 6,   // restart in progress
  BGI_FLAG_NO_SCRIPT      = 7,   // don't add to script buffer
  BGI_FLAG_DBL_CLK        = 8,   // enable double click on joystick
  BGI_FLAG_SOUNDON        = 9,   // sound state
  BGI_FLAG_TRACE_ENABLE   = 10,  // enable tracing
  BGI_FLAG_HAS_NOISE      = 11,  // machine has noise channel
  BGI_FLAG_RESTORE        = 12,  // restore in progress
  BGI_FLAG_ENABLE_SELECT  = 13,  // allow inventory selection
  BGI_FLAG_ENABLE_MENU    = 14,
  BGI_FLAG_LEAVE_WIN      = 15,  // leave windows on screen
  BGI_FLAG_NO_PRMPT_RSTRT = 16,  // don't prompt on restart
} BgiFlag;

// ----------------------------------------------------------------------------
// Direction convention (AGI-inspired)
// ----------------------------------------------------------------------------
// AGI directions: 0=stopped, 1..8 = 8-way (clockwise-ish).
// Your current runtime uses 0/2/4/6 as N/W/S/E for simplicity.
// Keep both documented here; pick one and stick to it.

typedef enum BgiDir {
  BGI_DIR_STOP = 0,

  // Full AGI 8-way (optional)
  BGI_DIR_N  = 1,
  BGI_DIR_NE = 2,
  BGI_DIR_E  = 3,
  BGI_DIR_SE = 4,
  BGI_DIR_S  = 5,
  BGI_DIR_SW = 6,
  BGI_DIR_W  = 7,
  BGI_DIR_NW = 8,
} BgiDir;

// ----------------------------------------------------------------------------
// Helpers (small inline utilities)
// ----------------------------------------------------------------------------

static inline uint8_t bgi_var_get(const uint8_t var[BGI_NUM_VARS], BgiVar k) {
  return var[(uint8_t)k];
}

static inline void bgi_var_set(uint8_t var[BGI_NUM_VARS], BgiVar k, uint8_t v) {
  var[(uint8_t)k] = v;
}

static inline bool bgi_flag_get(const uint8_t flag[BGI_NUM_FLAGS], BgiFlag k) {
  return flag[(uint8_t)k] != 0;
}

static inline void bgi_flag_set(uint8_t flag[BGI_NUM_FLAGS], BgiFlag k, bool on) {
  flag[(uint8_t)k] = on ? 1u : 0u;
}

#ifdef __cplusplus
}
#endif

#endif // BGI_GAME_H
