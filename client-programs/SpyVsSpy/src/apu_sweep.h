#pragma once
/* Mutable pulse period is distinct from last CPU-written timer registers.
 * Sweep changes it without changing those register mirrors. Raw sweep control
 * is supplied from the existing authoritative register array.
 */
#define SPY_SWEEP_TIMER 0 /* LE16, hardware 11-bit period */
#define SPY_SWEEP_DIVIDER 2
#define SPY_SWEEP_RELOAD 3
#define SPY_SWEEP_PERIOD 4 /* decoded P+1, or zero before first control write */
#define SPY_SWEEP_BYTES 5
