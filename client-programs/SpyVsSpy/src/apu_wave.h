#pragma once
/* Source-CPU-clock timer/sequencer state. Period is the reload value, so an
 * expiry interval is period+1 clocks. CPU register writes and frame control
 * binding are the caller's responsibility. No DDS step/rate quantization.
 * Two pulse records, one triangle and one noise record total 25 bytes.
 * Snapshot all fields, including retained DAC levels on stopped channels.
 */
#define SPY_WAVE_TIMER 0 /* remaining clocks, LE16 */
#define SPY_WAVE_PERIOD 2 /* timer reload, LE16 */
#define SPY_WAVE_PHASE 4 /* pulse 0..7 or triangle 0..31 */
#define SPY_WAVE_DAC 5
#define SPY_WAVE_TONAL_BYTES 6
#define SPY_WAVE_NOISE_LFSR 4 /* 15-bit value, LE16 */
#define SPY_WAVE_NOISE_DAC 6
#define SPY_WAVE_NOISE_BYTES 7
#define SPY_WAVE_PULSE1 0
#define SPY_WAVE_PULSE2 6
#define SPY_WAVE_TRIANGLE 12
#define SPY_WAVE_NOISE 18
#define SPY_WAVE_BYTES 25
