#pragma once
#include "apu_bus.h"
#include "apu_envelope.h"
#include "apu_sweep.h"
#include "apu_triangle.h"
/* Version 1 caller-owned counter/control bus. The first 52 bytes retain the
 * existing counter bus layout, including its timestamp at bytes 48..51.
 * The added controls require complete 73-byte snapshots, not old 52-byte ones.
 * This still excludes oscillator/timer phase and physical audio output.
 */
#define SPY_TONE_ENV1 SPY_APU_BUS_BYTES
#define SPY_TONE_ENV2 (SPY_TONE_ENV1+SPY_ENVELOPE_BYTES)
#define SPY_TONE_ENV_NOISE (SPY_TONE_ENV2+SPY_ENVELOPE_BYTES)
#define SPY_TONE_SWEEP1 (SPY_TONE_ENV_NOISE+SPY_ENVELOPE_BYTES)
#define SPY_TONE_SWEEP2 (SPY_TONE_SWEEP1+SPY_SWEEP_BYTES)
#define SPY_TONE_TRIANGLE (SPY_TONE_SWEEP2+SPY_SWEEP_BYTES)
#define SPY_TONE_BUS_BYTES (SPY_TONE_TRIANGLE+SPY_TRI_LINEAR_BYTES)
