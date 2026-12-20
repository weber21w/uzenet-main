#pragma once
/* Native fixed-pair presentation layout. No game-state or executable overlays.
 * Existing unused rollback reservation is presentation storage in this target;
 * rollback is not implemented and needs a new measured allocation. */
#define SPY_OWNED_LEFT 48
#define SPY_OWNED_TOP 8
#define SPY_OWNED_WIDTH 160
#define SPY_OWNED_HEIGHT 224
#define SPY_OWNED_ROW_BYTES 90
#define SPY_OWNED_BG_ROW_BYTES 50
#define SPY_OWNED_BG_BASE 0x10800
#define SPY_OWNED_ADMIT_BASE 0x133c0
#define SPY_OWNED_OAM_HISTORY 0x15940
#define SPY_OWNED_PALETTE_STAGE 0x15a40
#define SPY_OWNED_ADMIT_COUNTS 0x15e41
#define SPY_OWNED_FRONT0 0x16000
#define SPY_OWNED_FRONT1 (SPY_OWNED_FRONT0+SPY_OWNED_ROW_BYTES*SPY_OWNED_HEIGHT)
#define SPY_OWNED_DATA_END (SPY_OWNED_FRONT1+SPY_OWNED_ROW_BYTES*SPY_OWNED_HEIGHT)
#define SPY_OWNED_READ_END (SPY_OWNED_DATA_END+18)
#define SPY_OWNED_WORK_BYTES 256
#define SPY_OWNED_PALETTE_ROW 160
#define SPY_OWNED_CHR_ROW 176
#if SPY_OWNED_BG_BASE+SPY_OWNED_BG_ROW_BYTES*SPY_OWNED_HEIGHT != SPY_OWNED_ADMIT_BASE
#error Background and admission arenas must be adjacent
#endif
#if SPY_OWNED_ADMIT_BASE+32*SPY_OWNED_HEIGHT > 0x15000
#error Admission rows overlap source PPU state
#endif
#if SPY_OWNED_OAM_HISTORY < 0x15924 || SPY_OWNED_OAM_HISTORY+256 != SPY_OWNED_PALETTE_STAGE
#error Published OAM/history/palette regions overlap
#endif
#if SPY_OWNED_PALETTE_STAGE+1025 != SPY_OWNED_ADMIT_COUNTS || SPY_OWNED_ADMIT_COUNTS+SPY_OWNED_HEIGHT > SPY_OWNED_FRONT0
#error Palette/admission metadata overlaps scanout
#endif
#if SPY_OWNED_READ_END > 0x20000
#error Presentation, including final prefetch, exceeds128KiB SPI RAM
#endif
