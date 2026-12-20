#pragma once
#include "apu_model.h"
/* Version 1 caller-owned status-counter bus. No waveform or wall clock.
 * The scheduler supplies source CPU timestamps, modulo 2^32, at the actual
 * bus-access cycle. Service gaps must be <=65535 clocks. A larger/backward
 * delta returns 3 atomically; unsupported accesses return 2 atomically.
 * Keep this state in authoritative snapshots together with the source clock.
 */
#define SPY_APU_BUS_CLOCK SPY_APU_STATE_BYTES
#define SPY_APU_BUS_BYTES (SPY_APU_STATE_BYTES+4)
