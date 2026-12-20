#pragma once
#include "sparse_dirty_field.h"
#include "ppu_config.h"
/* Experimental retained-image allocation, beyond the existing 128 KiB cold
 * planner arena. Addressable RAM must reach SPY_RETAIN_END (256 KiB hardware
 * for this tested layout). This is not a complete-game/rollback capacity bound.
 */
#define SPY_RETAIN_BASE 0x20000
#define SPY_RETAIN_HEADER 32
#define SPY_RETAIN_SLOTS (SPY_RETAIN_BASE+SPY_RETAIN_HEADER)
#define SPY_RETAIN_STRIDE 128
#define SPY_RETAIN_SELECTOR 100
#define SPY_RETAIN_ADMITTED 116
#define SPY_RETAIN_LENGTH 117
#define SPY_RETAIN_OLD_NT (SPY_RETAIN_SLOTS+240*SPY_RETAIN_STRIDE)
#define SPY_RETAIN_OLD_OAM (SPY_RETAIN_OLD_NT+2048)
#define SPY_RETAIN_END (SPY_RETAIN_OLD_OAM+256)
#define SPY_RETAIN_DIRTY_BASE 0x1e640
#if SPY_RETAIN_DIRTY_BASE+SPY_DIRTY_FIELD_BYTES > SPY_SPI_LIMIT
#error Retained dirty map exceeds the existing cold-phase arena
#endif
