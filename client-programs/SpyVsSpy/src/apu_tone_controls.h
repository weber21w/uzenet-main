#pragma once
/* Read-only effective controls from the 73-byte tone bus. CPU timer mirrors
 * are not substituted for swept pulse periods. Volumes are raw 0..15 levels,
 * before any output gain or nonlinear DAC curve. No DDS/rate clipping here.
 */
#define SPY_CONTROLS_PULSE1 0 /* period LE16, duty 0..3, volume 0..15 */
#define SPY_CONTROLS_PULSE2 4
#define SPY_CONTROLS_TRIANGLE 8 /* period LE16, sequencer-advance gate */
#define SPY_CONTROLS_NOISE 11 /* period-table index, short-mode boolean, volume */
#define SPY_CONTROLS_BYTES 14
