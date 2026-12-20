#pragma once
#include "apu_bus.h"
#include "ppu_config.h"
/* Caller-owned deterministic device context. This limited adapter covers the
 * original NMI's PPU side effects and the game's existing APU counter bus.
 * It does not implement general PPUSTATUS, NMI-line or waveform behavior.
 */
#ifndef SPY_DEVICE_CONTEXT
#define SPY_DEVICE_CONTEXT spy_device_context
#endif
#define SPY_DEVICE_CONTROL 0
#define SPY_DEVICE_OAMADDR 1
#define SPY_DEVICE_SCROLL_X 2
#define SPY_DEVICE_SCROLL_Y 3
#define SPY_DEVICE_LATCH 4
#define SPY_DEVICE_APU 8
#define SPY_DEVICE_BYTES (SPY_DEVICE_APU+SPY_APU_BUS_BYTES)
/* Published OAM follows the existing four PPU metadata bytes. */
#define SPY_DEVICE_OAM (SPY_PPU_REGISTERS+4)
