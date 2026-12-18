#include "amoebax_sd.h"
#include "amoebax_adpcm.h"

#ifdef __AVR__
#include <pff.h>
#else
#include "stub/pff.h"
#endif

#define AXSD_HEADER_SIZE 16u
#define AXSD_ENTRY_SIZE 16u
#define AXSD_TYPE_BACKGROUND 1u
#define AXSD_VERSION 1u
#define AXSD_TILE_BYTES 64u
#define AXSD_BG_TILE_BYTES ((u16)AX_SD_BG_USER_TILES * AXSD_TILE_BYTES)
#define AXSD_BG_PAYLOAD_BYTES ((u32)AXSD_BG_TILE_BYTES + AX_SD_BG_MAP_BYTES)

static FATFS ax_sd_fs;
static u8 ax_sd_ready;
static u8 ax_sd_entry_count;

static u16 AX_LE16(const u8 *p)
{
	return (u16)p[0] | ((u16)p[1] << 8);
}

static u32 AX_LE32(const u8 *p)
{
	return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static u8 AX_SDReadExact(void *dst, u16 len)
{
	WORD br = 0u;
	if (pf_read(dst, len, &br) != FR_OK) return 0u;
	return (u8)(br == len);
}

static u8 AX_SDOpenBundle(void)
{
	u8 h[AXSD_HEADER_SIZE];
	if (pf_open(AX_SD_ROM_FILENAME) != FR_OK) return 0u;
	if (pf_lseek(AX_SD_DEPENDENCY_OFFSET) != FR_OK) return 0u;
	if (!AX_SDReadExact(h, sizeof(h))) return 0u;
	if (h[0] != 'A' || h[1] != 'X' || h[2] != 'S' || h[3] != 'D' || h[4] != AXSD_VERSION) return 0u;
	if (AX_LE32(h + 8) != AXSD_HEADER_SIZE) return 0u;
	ax_sd_entry_count = h[5];
	return (u8)(ax_sd_entry_count != 0u);
}

/* Directory offsets are intentionally not cached in SRAM. Background changes
 * happen once per match, so scanning a few 16-byte directory records is much
 * cheaper than permanently reserving four u32 offsets. */
static u8 AX_SDFindBackground(u8 theme, u32 *offset)
{
	u8 e[AXSD_ENTRY_SIZE];
	u8 i;
	if (pf_lseek(AX_SD_DEPENDENCY_OFFSET + AXSD_HEADER_SIZE) != FR_OK) return 0u;
	for (i = 0u; i < ax_sd_entry_count; ++i) {
		if (!AX_SDReadExact(e, sizeof(e))) return 0u;
		if (e[0] == AXSD_TYPE_BACKGROUND && e[1] == theme) {
			if (AX_LE32(e + 8) != AXSD_BG_PAYLOAD_BYTES ||
			    AX_LE16(e + 12) != AX_SD_BG_USER_TILES ||
			    AX_LE16(e + 14) != (u16)((AX_SD_BG_MAP_W << 8) | AX_SD_BG_MAP_H)) return 0u;
			*offset = AX_LE32(e + 4);
			return 1u;
		}
	}
	return 0u;
}

void AX_SDInit(void)
{
	u8 tries;
	ax_sd_ready = 0u;
	ax_sd_entry_count = 0u;
	for (tries = 0u; tries < 10u; ++tries) {
		if (pf_mount(&ax_sd_fs) == FR_OK) {
			if (AX_SDOpenBundle()) ax_sd_ready = 1u;
			break;
		}
		WaitVsync(2);
	}
}

u8 AX_SDReady(void)
{
	return ax_sd_ready;
}

static u8 AX_SDLoadBackgroundInner(u8 theme)
{
	u32 rel;
	WORD br;
	if (!ax_sd_ready || theme >= AX_SD_BG_THEME_COUNT) return 0u;
	if (!AX_SDFindBackground(theme, &rel) ||
	    pf_lseek(AX_SD_DEPENDENCY_OFFSET + rel) != FR_OK) {
		ax_sd_ready = 0u;
		return 0u;
	}

	/* Mode 3 user RAM tiles are contiguous. Read all protected background tiles in one Petit FatFs transfer. */
	br = 0u;
	if (pf_read(GetUserRamTile(0u), AXSD_BG_TILE_BYTES, &br) != FR_OK || br != AXSD_BG_TILE_BYTES) {
		ax_sd_ready = 0u;
		return 0u;
	}

	/* The packed map already contains final raw Mode 3 VRAM indices: 0..14 for
	 * user RAM tiles and RAM_TILES_COUNT for the ROM blank. This lets the full
	 * 30x26 map DMA-like straight into linear vram[] in one read, with no 780-byte
	 * post-conversion loop and no per-row filesystem calls. */
	br = 0u;
	if (pf_read(vram, AX_SD_BG_MAP_BYTES, &br) != FR_OK || br != AX_SD_BG_MAP_BYTES) {
		ax_sd_ready = 0u;
		return 0u;
	}
	return 1u;
}

u8 AX_SDLoadBackground(u8 theme)
{
	u8 ok;
	AX_AdpcmSuspend();
	EmulatorHint(EMU_HINT_SPEED,1);
	ok=AX_SDLoadBackgroundInner(theme);
	EmulatorHint(EMU_HINT_SPEED,0);
	AX_AdpcmResume();
	return ok;
}
