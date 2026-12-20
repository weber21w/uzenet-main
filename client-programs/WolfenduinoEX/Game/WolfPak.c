#include "WolfPak.h"
#include "WolfSpi.h"
#include "WolfMusic.h"
#include "WolfNetwork.h"

#if defined(__AVR__) && !defined(HOST_BUILD)
#include <petitfatfs/pffconf.h>
#include <petitfatfs/diskio.h>
#include <petitfatfs/pff.h>
#include <uzebox.h>
#include <util/atomic.h>
#else
#include <stdio.h>
#endif

static WolfPakHeader WolfPak_header;
static bool WolfPak_isMounted = false;
static bool WolfPak_isOpen = false;

#if defined(__AVR__) && !defined(HOST_BUILD)
static FATFS WolfPak_fileSystem;
extern u8 rcv_spi(void);
#else
static FILE* WolfPak_file = NULL;
#endif

/* The draw buffer is scratch only inside explicit boot/level loading scopes.
 * front_buffer remains the visible splash until the two-second deadline. */
static bool WolfPak_loading;
#if defined(__AVR__) && !defined(HOST_BUILD)
extern uint8_t *front_buffer;
extern uint8_t first_render_line, render_lines_count;
extern uint8_t fg_color, bg_color;
static uint16_t WolfPak_loadStarted;
static uint8_t WolfPak_savedFirst, WolfPak_savedLines, WolfPak_savedFg, WolfPak_savedBg;
static volatile bool WolfPak_progressVisible;
static uint8_t WolfPak_splashTicks, WolfPak_minimumTicks;
static void WolfPak_loadingVsync(void);
#endif

void WolfPak_beginLoading(uint8_t splashTicks)
{
    WolfPak_loading = true;
#if defined(__AVR__) && !defined(HOST_BUILD)
    WolfPak_loadStarted = (uint16_t)GetVsyncCounter();
    WolfPak_savedFirst = first_render_line;
    WolfPak_savedLines = render_lines_count;
    WolfPak_savedFg = fg_color;
    WolfPak_savedBg = bg_color;
    WolfPak_progressVisible = false;
    WolfPak_minimumTicks = WolfPak_splashTicks = splashTicks;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { SetUserPostVsyncCallback(WolfPak_loadingVsync); }
    /* Bulk reads also pump live UART deadlines during an online session. */
    if(WolfNetwork_getMode()==WolfNetworkMode_Single) EmulatorHint(EMU_HINT_SPEED,1);
#endif
}

#if defined(__AVR__) && !defined(HOST_BUILD)
/* Runs once per field even during a long FAT-chain seek. No SPI or audio work.
 * Remove the callback after the transition, so gameplay has no polling cost. */
static void WolfPak_loadingVsync(void)
{
    if(--WolfPak_splashTicks) return;
    memset(front_buffer, 0, 128);
    front_buffer[0] = 1;
    fg_color = 7; /* Uzebox RGB332 red */
    bg_color = 0;
    first_render_line = WolfPak_savedFirst + WolfPak_savedLines/2;
    render_lines_count = 1;
    WolfPak_progressVisible = true;
    SetUserPostVsyncCallback(NULL);
}
#endif

static void WolfPak_progress(uint32_t done, uint32_t total)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
    if(!WolfPak_loading || !WolfPak_progressVisible) return;
    uint8_t pixels = total ? (uint32_t)done * 128u / total : 0;
    if(!pixels) pixels = 1;
    for(uint8_t i=0; i<128; ++i) front_buffer[i] = i < pixels ? 1 : 0;
#else
    (void)done; (void)total;
#endif
}

void WolfPak_endLoading(void)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
    EmulatorHint(EMU_HINT_SPEED,0);
    WolfMusic_waitFramePaced(WolfPak_loadStarted, WolfPak_minimumTicks);
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { SetUserPostVsyncCallback(NULL); }
    if(WolfPak_progressVisible)
    {
        /* Restore in vertical blank. Changing the render window mid-field
         * could make the kernel enter the video routine twice in that field. */
        WolfMusic_waitFramePaced((uint16_t)GetVsyncCounter(), 1);
        memset(front_buffer, 0, 1024);
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
        {
            first_render_line = WolfPak_savedFirst;
            render_lines_count = WolfPak_savedLines;
            fg_color = WolfPak_savedFg;
            bg_color = WolfPak_savedBg;
        }
    }
#endif
    WolfPak_loading = false;
}

#define WOLFPAK_SD_READ_BASE_CYCLES	4000u
#define WOLFPAK_SD_READ_BYTE_CYCLES	96u

static uint16_t WolfPak_sdReadCycles(uint16_t len)
{
	uint32_t cycles = (uint32_t)WOLFPAK_SD_READ_BASE_CYCLES + ((uint32_t)WOLFPAK_SD_READ_BYTE_CYCLES * (uint32_t)len);
	if(cycles > 0xff00u)
	{
		return 0xff00u;
	}
	return (uint16_t)cycles;
}

static uint16_t WolfPak_readLe16(const uint8_t* p)
{
	return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t WolfPak_readLe32(const uint8_t* p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void WolfPak_decodeHeader(const uint8_t* raw, WolfPakHeader* header)
{
	header->magic = WolfPak_readLe32(&raw[0]);
	header->version = WolfPak_readLe16(&raw[4]);
	header->entryCount = WolfPak_readLe16(&raw[6]);
	header->dirOffset = WolfPak_readLe32(&raw[8]);
	header->dataOffset = WolfPak_readLe32(&raw[12]);
}

static void WolfPak_decodeEntry(const uint8_t* raw, WolfPakEntry* entry)
{
	entry->id = WolfPak_readLe16(&raw[0]);
	entry->type = raw[2];
	entry->flags = raw[3];
	entry->offset = WolfPak_readLe32(&raw[4]);
	entry->packedLen = WolfPak_readLe32(&raw[8]);
	entry->unpackedLen = WolfPak_readLe32(&raw[12]);
}

static void WolfPak_waitSdMisoIdle(void)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
	while(rcv_spi() != 0xff)
	{
	}
#endif
}

static bool WolfPak_readAt(uint32_t offset, void* dst, uint16_t len)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
	WORD bytesRead;
	uint8_t tries = 0;
	/* The published UZE includes the unchanged pack at sector 128. */
	offset += 65536UL;

	while(tries < 4)
	{
		bytesRead = 0;
		/* Loading screens deliberately stop playback; no SD access is needed
		 * during gameplay. The scanline consumer never touches SPI. */
		WolfMusic_stopAllPlayback();
		WolfSpi_waitVsyncSafe(WolfPak_sdReadCycles(len));
		if(WolfPak_fileSystem.fptr == offset || pf_lseek((DWORD)offset) == FR_OK)
		{
			FRESULT result = pf_read(dst, (WORD)len, &bytesRead);
			WolfPak_waitSdMisoIdle();
			if(result == FR_OK && bytesRead == len)
			{
				return true;
			}
		}
		tries++;
	}

	return false;
#else
	if(WolfPak_file == NULL)
	{
		return false;
	}
	if(fseek(WolfPak_file, (long)offset, SEEK_SET) != 0)
	{
		return false;
	}
	return fread(dst, 1, len, WolfPak_file) == len;
#endif
}

bool WolfPak_mountSd(void)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
	FRESULT res = FR_NOT_READY;
	uint8_t i;

	if(WolfPak_isMounted)
	{
		return true;
	}

	for(i = 0; i < 10; i++)
	{
		res = pf_mount(&WolfPak_fileSystem);
		if(res == FR_OK)
		{
			WolfPak_isMounted = true;
			return true;
		}
	}

	ERROR(PSTR("SD CARD MOUNT ERROR"));
	return false;
#else
	WolfPak_isMounted = true;
	return true;
#endif
}

bool WolfPak_open(void)
{
	uint8_t raw[WOLFPAK_HEADER_SIZE];

	if(WolfPak_isOpen)
	{
		return true;
	}

#if defined(__AVR__) && !defined(HOST_BUILD)
	if(!WolfPak_mountSd())
	{
		return false;
	}

	if(pf_open("WOLFEX.UZE") != FR_OK)
	{
		ERROR(PSTR("NO WOLFEX.UZE FOUND"));
		return false;
	}
#else
	WolfPak_file = fopen(WOLFPAK_FILENAME, "rb");
	if(WolfPak_file == NULL)
	{
		return false;
	}
#endif

	if(!WolfPak_readAt(0, raw, sizeof(raw)))
	{
		return false;
	}

	WolfPak_decodeHeader(raw, &WolfPak_header);
	if(WolfPak_header.magic != WOLFPAK_MAGIC || WolfPak_header.version != WOLFPAK_VERSION)
	{
		ERROR(PSTR("BAD WOLF3D.PAK"));
		return false;
	}

    /* Bank 0 reserves 4 KiB at 0xa000 for the directory. Keeping it there
     * avoids seeking back to sector zero before every resource, then walking
     * the FAT chain all the way forward through the large music pack again. */
    if(WolfPak_header.entryCount > WOLF_SPI_PAK_DIR_BYTES/WOLFPAK_DIR_ENTRY_SIZE) return false;
    for(uint16_t n=0; n<WolfPak_header.entryCount; ++n)
    {
        uint16_t pos = n * WOLFPAK_DIR_ENTRY_SIZE;
        if(!WolfPak_readAt(WolfPak_header.dirOffset + pos, raw, sizeof(raw))) return false;
        WolfSpi_write(WOLF_SPI_PAK_DIR_BANK, WOLF_SPI_PAK_DIR_ADDR + pos, raw, sizeof(raw));
    }
	WolfPak_isOpen = true;
	return true;
}

bool WolfPak_find(uint16_t id, WolfPakEntry* outEntry)
{
	uint8_t raw[WOLFPAK_DIR_ENTRY_SIZE];

	if(!WolfPak_open())
	{
		return false;
	}

	for(uint16_t n = 0; n < WolfPak_header.entryCount; n++)
	{
        WolfPakEntry entry;
        WolfSpi_read(WOLF_SPI_PAK_DIR_BANK, WOLF_SPI_PAK_DIR_ADDR + n*WOLFPAK_DIR_ENTRY_SIZE, raw, sizeof(raw));

		WolfPak_decodeEntry(raw, &entry);
		if(entry.id == id)
		{
			*outEntry = entry;
			return true;
		}
	}

	return false;
}

bool WolfPak_copyToSpi(uint16_t id, uint8_t bank, uint16_t addr, uint32_t maxLen, uint32_t* outLen)
{
	WolfPakEntry entry;
#if defined(__AVR__) && !defined(HOST_BUILD)
    /* Scoped bulk loads borrow the idle draw buffer. Other resource reads
     * retain the small audio-ring buffer to preserve partially drawn menus. */
    extern volatile uint8_t audio_music_ring[192];
    uint8_t *buffer = WolfPak_loading ? sBuffer : (uint8_t *)audio_music_ring;
#else
    uint8_t buffer[512];
#endif
	uint32_t remaining;
	uint32_t src;
	uint32_t dst;

    WolfMusic_stopAllPlayback();
	if(!WolfPak_find(id, &entry))
	{
		return false;
	}

	if(entry.flags != WRES_FLAG_NONE || entry.packedLen != entry.unpackedLen || entry.packedLen > maxLen)
	{
		return false;
	}

	remaining = entry.packedLen;
	src = entry.offset;
	dst = ((uint32_t)bank << 16) | addr;
	if(dst + remaining > ((uint32_t)WolfSpi_getBankCount() << 16)) return false;

	while(remaining != 0)
	{
		/* Stop at the source sector boundary: Petit FAT rereads a whole
         * sector for every partial read. Align the next transfer exactly. */
        uint16_t limit = WolfPak_loading ? 512u : 128u;
        uint16_t sectorRemaining = 512u - (uint16_t)(src & 511u);
        if(limit > sectorRemaining) limit = sectorRemaining;
        uint16_t chunk = remaining > limit ? limit : (uint16_t)remaining;
		uint32_t bankRemaining = 0x10000UL - (uint16_t)dst;
		if(chunk > bankRemaining) chunk = (uint16_t)bankRemaining;
		if(!WolfPak_readAt(src, buffer, chunk))
		{
			return false;
		}
		WolfSpi_writeEx(WOLF_SPI_USER_SECTION_PAK_COPY_WRITE, (uint8_t)(dst >> 16), (uint16_t)dst, buffer, chunk);
		src += chunk;
		dst += chunk;
		remaining -= chunk;
        WolfPak_progress(entry.packedLen - remaining, entry.packedLen);
        WolfNetwork_pump();
	}

	if(outLen != NULL)
	{
		*outLen = entry.unpackedLen;
	}
	return true;
}

bool WolfPak_loadLevelToSpi(uint8_t level)
{
	uint32_t len;

	if(level >= WOLFPAK_LEVEL_COUNT)
	{
		return false;
	}

	if(!WolfPak_copyToSpi((uint16_t)(WRES_LEVEL_BASE + level), WOLF_SPI_BANK_LEVEL, WOLF_SPI_LEVEL_ADDR, WOLF_SPI_LEVEL_SIZE, &len))
	{
		ERROR(PSTR("LEVEL LOAD FAILED"));
		return false;
	}

	if(len != WOLFPAK_LEVEL_SIZE) return false;
    return WolfPak_copyToSpi(WRES_PVS_BASE + level, WOLF_SPI_PVS_BANK, 0,
        WOLF_SPI_PVS_BYTES, &len) && len == WOLF_SPI_PVS_BYTES;
}
bool WolfPak_loadBossSpriteToSpi(uint8_t bossId)
{
	uint32_t len;

	if(!WolfPak_copyToSpi((uint16_t)(WRES_SPRITE_BOSS_BASE + bossId), WOLF_SPI_BANK_RESOURCE, WOLF_SPI_BOSS_SPRITE_ADDR, WOLF_SPI_BOSS_SPRITE_SIZE, &len))
	{
		ERROR(PSTR("BOSS SPRITE LOAD FAILED"));
		return false;
	}

	return len <= WOLF_SPI_BOSS_SPRITE_SIZE;
}


bool WolfPak_loadPlayerSpriteToSpi(uint8_t playerId)
{
	uint32_t len;

	if(!WolfPak_copyToSpi((uint16_t)(WRES_SPRITE_PLAYER_BASE + playerId), WOLF_SPI_BANK_RESOURCE, WOLF_SPI_PLAYER_SPRITE_ADDR, WOLF_SPI_PLAYER_SPRITE_SIZE, &len))
	{
		ERROR(PSTR("PLAYER SPRITE LOAD FAILED"));
		return false;
	}

	return len <= WOLF_SPI_PLAYER_SPRITE_SIZE;
}



bool WolfPak_loadRegisteredEnemySpritesToSpi(void)
{
#if WOLF3D_ENABLE_OFFICER || WOLF3D_ENABLE_MUTANT
	uint32_t len;
#endif

#if WOLF3D_ENABLE_OFFICER
	if(!WolfPak_copyToSpi(WRES_SPRITE_ENEMY_OFFICER, WOLF_SPI_BANK_RESOURCE, WOLF_SPI_ENEMY_OFFICER_ADDR, WOLF_SPI_ENEMY_OFFICER_SIZE, &len))
	{
		ERROR(PSTR("OFFICER SPRITE LOAD FAILED"));
		return false;
	}
	if(len > WOLF_SPI_ENEMY_OFFICER_SIZE)
	{
		ERROR(PSTR("OFFICER SPRITE TOO LARGE"));
		return false;
	}
#endif

#if WOLF3D_ENABLE_MUTANT
	if(!WolfPak_copyToSpi(WRES_SPRITE_ENEMY_MUTANT, WOLF_SPI_BANK_RESOURCE, WOLF_SPI_ENEMY_MUTANT_ADDR, WOLF_SPI_ENEMY_MUTANT_SIZE, &len))
	{
		ERROR(PSTR("MUTANT SPRITE LOAD FAILED"));
		return false;
	}
	if(len > WOLF_SPI_ENEMY_MUTANT_SIZE)
	{
		ERROR(PSTR("MUTANT SPRITE TOO LARGE"));
		return false;
	}
#endif

	return true;
}

bool WolfPak_loadWeaponSpritesToSpi(void)
{
    /* Resource IDs are contiguous; retain each destination's capacity check. */
    static const uint16_t slots[][2] PROGMEM = {
        {WOLF_SPI_WEAPON_PISTOL_ADDR, WOLF_SPI_WEAPON_PISTOL_SIZE},
        {WOLF_SPI_WEAPON_KNIFE_ADDR, WOLF_SPI_WEAPON_KNIFE_SIZE},
        {WOLF_SPI_WEAPON_MACHINEGUN_ADDR, WOLF_SPI_WEAPON_MACHINEGUN_SIZE},
        {WOLF_SPI_WEAPON_CHAINGUN_ADDR, WOLF_SPI_WEAPON_CHAINGUN_SIZE},
#if WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS
        {WOLF_SPI_WEAPON_ROCKET_ADDR, WOLF_SPI_WEAPON_ROCKET_SIZE},
        {WOLF_SPI_WEAPON_FLAME_ADDR, WOLF_SPI_WEAPON_FLAME_SIZE},
#endif
    };
    for(uint8_t i=0; i<sizeof(slots)/sizeof(slots[0]); ++i)
        if(!WolfPak_copyToSpi(WRES_SPRITE_WEAPON_BASE+i, WOLF_SPI_BANK_RESOURCE,
            pgm_read_word(&slots[i][0]), pgm_read_word(&slots[i][1]), NULL)) return false;
    return true;
}
