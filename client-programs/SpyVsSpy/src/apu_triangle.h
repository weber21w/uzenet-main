#pragma once
/* Raw $4008 supplies reload count and control. Timer and length remain with
 * the other APU state; this state controls sequencer advancement, not a DAC
 * zero/mute operation. A stopped triangle retains its last output level.
 */
#define SPY_TRI_LINEAR_COUNTER 0
#define SPY_TRI_LINEAR_RELOAD 1
#define SPY_TRI_LINEAR_BYTES 2
