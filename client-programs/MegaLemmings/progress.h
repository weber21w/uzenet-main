#ifndef MEGALEMMINGS_PROGRESS_H
#define MEGALEMMINGS_PROGRESS_H

#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16;
#else
#include <uzebox.h>
#endif

/* The complete Lix tutorial/single source set currently has 874 candidates.
 * Four 30-byte Uzebox EEPROM data blocks provide 960 stable completion bits.
 * A curated level stores its source ordinal, so reordering/adding selector
 * entries does not move an existing level's completion flag. */
#define MEGALEMMINGS_PROGRESS_MAX_SOURCE 960u

/* EEPROM's 32-byte block must exist only while the EEPROM operation runs,
 * not in every inlined input/physics/loading caller's permanent frame. */
u8 Progress_IsComplete(u16 sourceIndex) __attribute__((noinline));
u8 Progress_MarkComplete(u16 sourceIndex) __attribute__((noinline));
/* Read all four stable completion blocks in one burst of EEPROM operations.
 * `dst` must provide MEGALEMMINGS_PROGRESS_BYTES bytes. Missing/uninitialized
 * blocks are returned as zeroes. Intended for selector-wide navigation/counts. */
#define MEGALEMMINGS_PROGRESS_BYTES (MEGALEMMINGS_PROGRESS_MAX_SOURCE/8u)
u8 Progress_LoadCompletionBits(u8 *dst,u8 bytes);

/* Small release-profile block, separate from the stable source-index completion
 * bitmap. The selected solo level and audio mode survive power cycles without
 * coupling either setting to selector order or replay proof data. */
u8 Progress_LoadProfile(u16 *lastLevel,u8 *audioMode) __attribute__((noinline));
u8 Progress_SetLastLevel(u16 level) __attribute__((noinline));
u8 Progress_SetAudioMode(u8 audioMode) __attribute__((noinline));

#ifdef MEGALEMMINGS_HOST
void Progress_HostClear(void);
#endif

#endif
