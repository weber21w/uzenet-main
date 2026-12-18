#pragma once
/* Version 1 of the caller-owned SMB3/Zelda four-voice output state.
 * Controls are already converted to DDS steps/gains by a future register
 * frontend; this is separate from the authoritative 52-byte APU counter bus.
 * Snapshot it only where needed by the eventual confirmed-output policy.
 */
#define SPY_INLINE_PULSE1 0 /* phase LE16, step LE16, amplitude, duty threshold */
#define SPY_INLINE_PULSE2 6
#define SPY_INLINE_TRIANGLE 12 /* phase LE16, step LE16, nonzero gate */
#define SPY_INLINE_NOISE_AMP 17
#define SPY_INLINE_NOISE_LFSR 18 /* LE16, 15-bit value */
#define SPY_INLINE_NOISE_MODE 20 /* zero: tap1, nonzero: tap6 */
#define SPY_INLINE_NOISE_DIVIDER 21
#define SPY_INLINE_NOISE_RELOAD 22
#define SPY_INLINE_LAST_SAMPLE 23
#define SPY_INLINE_BYTES 24
