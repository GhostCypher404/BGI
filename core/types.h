// ============================================================================
// agi_types.h — Modern AGI basic types (C11)
// ----------------------------------------------------------------------------
// - Uses C standard fixed-width types
// - Preserves AGI semantic naming where it adds clarity
// - No redefinition of standard macros (NULL, true/false, etc.)
// ============================================================================

#ifndef AGI_TYPES_H
#define AGI_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>   // NULL

// ---------------------------------------------------------------------------
// Fixed-width aliases (explicit size, portable)
// ---------------------------------------------------------------------------

typedef uint8_t   U8;
typedef int8_t    S8;
typedef uint16_t  U16;
typedef int16_t   S16;
typedef uint32_t  U32;
typedef int32_t   S32;
typedef uint64_t  U64;
typedef int64_t   S64;

// ---------------------------------------------------------------------------
// AGI semantic types (intent > storage)
// ---------------------------------------------------------------------------

// Text handling (AGI scripts / parser)
typedef uint8_t       TEXT;     // single text byte (ASCII / extended)
typedef TEXT*         STRPTR;   // pointer to text buffer

// Logic / VM semantics
typedef bool          BOOL;     // logical flag
typedef uint16_t      COUNT;    // counters, indices
typedef uint16_t      ENUM;     // script enums

// Time & resources
typedef int32_t       TIME_VAL; // milliseconds or ticks (engine-defined)

// File handles (keep semantic clarity)
typedef int32_t       FILE_HANDLE;
#define NO_HANDLE     (-1)

#endif // AGI_TYPES_H
