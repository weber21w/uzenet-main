#ifndef WOLFPAK_H_
#define WOLFPAK_H_

#include "Defines.h"

#define WOLFPAK_FILENAME		"WOLF3D.PAK"
#define WOLFPAK_MAGIC			0x4b503357UL	/* "W3PK" little endian */
#define WOLFPAK_VERSION		4 /* ADPCM resources plus required 2x2-region visibility masks */

#define WRES_TYPE_RAW			0
#define WRES_TYPE_LEVEL			1
#define WRES_TYPE_GUI			2
#define WRES_TYPE_MUSIC			3
#define WRES_TYPE_SPRITE		4
#define WRES_TYPE_SFX			5

#define WRES_FLAG_NONE			0x00

#define WRES_LEVEL_BASE			0x0000u
#define WRES_MUSIC_BASE			0x0100u
#define WRES_GUI_TITLE_BG		0x0200u
#define WRES_GUI_HELP_BG		0x0201u
#define WRES_GUI_WIN_BG			0x0202u
#define WRES_GUI_FLOOR_BG		0x0203u
#define WRES_GUI_FLOOR1_BG		0x0204u
#define WRES_GUI_FLOOR2_BG		0x0205u
#define WRES_GUI_UI			0x0210u
#define WRES_GUI_FACES			0x0211u
#define WRES_SPRITE_COMMON 0x0350u
#define WRES_SPRITE_BOSS_BASE		0x0300u
#define WRES_SPRITE_PLAYER_BASE		0x0310u
#define WRES_SPRITE_WEAPON_BASE	0x0320u
#define WRES_SPRITE_ENEMY_BASE		0x0330u
#define WRES_AUDIO_SFX		0x0340u
#define WRES_PVS_BASE 0x0400u
#define WRES_SPRITE_WEAPON_PISTOL	(WRES_SPRITE_WEAPON_BASE + 0u)
#define WRES_SPRITE_WEAPON_KNIFE	(WRES_SPRITE_WEAPON_BASE + 1u)
#define WRES_SPRITE_WEAPON_MACHINEGUN	(WRES_SPRITE_WEAPON_BASE + 2u)
#define WRES_SPRITE_WEAPON_CHAINGUN	(WRES_SPRITE_WEAPON_BASE + 3u)
#define WRES_SPRITE_WEAPON_ROCKET	(WRES_SPRITE_WEAPON_BASE + 4u)
#define WRES_SPRITE_WEAPON_FLAME	(WRES_SPRITE_WEAPON_BASE + 5u)
#define WRES_SPRITE_ENEMY_OFFICER	(WRES_SPRITE_ENEMY_BASE + 0u)
#define WRES_SPRITE_ENEMY_MUTANT	(WRES_SPRITE_ENEMY_BASE + 1u)

#define WOLFPAK_LEVEL_SIZE		((uint32_t)MAP_SIZE * (uint32_t)MAP_SIZE * 4u)
#ifndef WOLFPAK_LEVEL_COUNT
#define WOLFPAK_LEVEL_COUNT		WOLF3D_PAK_LEVEL_COUNT
#endif

#define WOLFPAK_DIR_ENTRY_SIZE		16
#define WOLFPAK_HEADER_SIZE		16

typedef struct WolfPakHeader
{
	uint32_t magic;
	uint16_t version;
	uint16_t entryCount;
	uint32_t dirOffset;
	uint32_t dataOffset;
} WolfPakHeader;

typedef struct WolfPakEntry
{
	uint16_t id;
	uint8_t type;
	uint8_t flags;
	uint32_t offset;
	uint32_t packedLen;
	uint32_t unpackedLen;
} WolfPakEntry;

void WolfPak_beginLoading(uint8_t splashTicks);
void WolfPak_endLoading(void);
bool WolfPak_mountSd(void);
bool WolfPak_open(void);
bool WolfPak_find(uint16_t id, WolfPakEntry* outEntry);
bool WolfPak_copyToSpi(uint16_t id, uint8_t bank, uint16_t addr, uint32_t maxLen, uint32_t* outLen);
bool WolfPak_loadLevelToSpi(uint8_t level);
bool WolfPak_loadBossSpriteToSpi(uint8_t bossId);
bool WolfPak_loadPlayerSpriteToSpi(uint8_t playerId);
bool WolfPak_loadWeaponSpritesToSpi(void);
bool WolfPak_loadRegisteredEnemySpritesToSpi(void);

#endif
