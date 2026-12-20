#pragma once
#include "storage_config.h"
/* Native rendering inputs in external work RAM. Two physical nametables for
 * the source ROM's vertical mirroring, plus the 32 logical palette entries.
 * Palette universal-color aliases are kept in agreement, as NES reads see them.
 * These are presentation state; rollback must rebuild them from source state
 * and queued services before publishing a corrected frame.
 */
#define SPY_PPU_NAMETABLES (SPY_SPI_WORK+0x0000)
#define SPY_PPU_PALETTE    (SPY_SPI_WORK+0x0800)
#define SPY_PPU_REGISTERS  (SPY_SPI_WORK+0x0820)
#define PPU_EFFECTIVE_MASK 0
#define PPU_ADDRESS_LO 1
#define PPU_ADDRESS_HI 2
#define PPU_LAST_REQUEST 3
