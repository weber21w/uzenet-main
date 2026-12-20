#ifndef WOLFSPI_H_
#define WOLFSPI_H_

#include "Defines.h"
#include "WolfSpritesGenerated.h"

#define WOLF_SPI_BANK_LEVEL		0
#define WOLF_SPI_BANK_RESOURCE		1

#define WOLF_SPI_LEVEL_ADDR		0x0000u
#define WOLF_SPI_LEVEL_SIZE		0x4000u
#define WOLF_SPI_LEVEL_HORIZ_ADDR	0x0000u
#define WOLF_SPI_LEVEL_VERT_ADDR	0x2000u
#define WOLF_SPI_LEVEL_ORIENT_SIZE	0x2000u

#define WOLF_SPI_WORLD_ACTOR_ADDR	0x4000u
#define WOLF_SPI_WORLD_ITEM_ADDR		0x5000u
#define WOLF_SPI_WORLD_DOOR_ADDR		0x5800u
#define WOLF_SPI_WORLD_ACTOR_CELL_ADDR	0x6000u
#define WOLF_SPI_WORLD_ITEM_CELL_ADDR	0x7000u
#define WOLF_SPI_WORLD_DOOR_CELL_ADDR	0x8000u
#define WOLF_SPI_WORLD_DIRTY_ADDR	0x9000u
#define WOLF_SPI_SEEN_WALL_ADDR		WOLF_SPI_WORLD_DIRTY_ADDR
#define WOLF_SPI_SEEN_WALL_SIZE		0x0080u
#define WOLF_SPI_WORLD_SCRATCH_ADDR	0x9800u
#define WOLF_SPI_MAP_WINDOW_ADDR 0x9800u
#define WOLF_SPI_WALL_COLUMNS_ADDR 0x9900u
/* Eight 64 KiB banks above the maximum music allocation. */
#define WOLF_SPI_PVS_BANK 32u
#define WOLF_SPI_PVS_BYTES 524288UL

/* Conservative row-presence flags: actors/items/doors, 64 bytes each. */
#define WOLF_SPI_WORLD_ROWS_ADDR 0xb000u

#define WOLF_SPI_PAK_DIR_BANK 0u
#define WOLF_SPI_PAK_DIR_ADDR 0xa000u
#define WOLF_SPI_PAK_DIR_BYTES 4096u
#define WOLF_SPI_GUI_ADDR		0x0800u
#define WOLF_SPI_COLD_CACHE_ADDR		0x2000u
#define WOLF_SPI_BOSS_SPRITE_ADDR	0x4000u
#define WOLF_SPI_BOSS_SPRITE_SIZE	0x2000u
#define WOLF_SPI_PLAYER_SPRITE_ADDR	0x6000u
#define WOLF_SPI_PLAYER_SPRITE_SIZE	0x1800u

#define WOLF_SPI_WEAPON_ROCKET_ADDR	0x7800u
#define WOLF_SPI_WEAPON_FLAME_ADDR	0x7b00u
#define WOLF_SPI_WEAPON_KNIFE_ADDR	0x7e00u
#define WOLF_SPI_WEAPON_PISTOL_ADDR	0x8000u
#define WOLF_SPI_WEAPON_MACHINEGUN_ADDR	0x8300u
#define WOLF_SPI_WEAPON_CHAINGUN_ADDR	0x8600u
#define WOLF_SPI_WEAPON_ROCKET_SIZE	(WOLF_SPI_WEAPON_FLAME_ADDR - WOLF_SPI_WEAPON_ROCKET_ADDR)
#define WOLF_SPI_WEAPON_FLAME_SIZE	(WOLF_SPI_WEAPON_KNIFE_ADDR - WOLF_SPI_WEAPON_FLAME_ADDR)
#define WOLF_SPI_WEAPON_KNIFE_SIZE	(WOLF_SPI_WEAPON_PISTOL_ADDR - WOLF_SPI_WEAPON_KNIFE_ADDR)
#define WOLF_SPI_WEAPON_PISTOL_SIZE	(WOLF_SPI_WEAPON_MACHINEGUN_ADDR - WOLF_SPI_WEAPON_PISTOL_ADDR)
#define WOLF_SPI_WEAPON_MACHINEGUN_SIZE	(WOLF_SPI_WEAPON_CHAINGUN_ADDR - WOLF_SPI_WEAPON_MACHINEGUN_ADDR)
#define WOLF_SPI_WEAPON_CHAINGUN_SIZE	0x0800u
#define WOLF_SPI_WEAPON_SPRITE_SIZE	(WOLF_SPI_WEAPON_CHAINGUN_ADDR + WOLF_SPI_WEAPON_CHAINGUN_SIZE - WOLF_SPI_WEAPON_ROCKET_ADDR)

#define WOLF_SPI_ENEMY_OFFICER_ADDR	0x8e00u
#define WOLF_SPI_ENEMY_OFFICER_SIZE	0x0800u
#define WOLF_SPI_ENEMY_MUTANT_ADDR	0x9600u
#define WOLF_SPI_ENEMY_MUTANT_SIZE	0x0800u

/*
 * User-side SPI transaction IDs.  These are intentionally small runtime
 * numbers: if VSync/audio skips an SPI read, WolfSpi_vsyncBlockedUserSection
 * records which user transaction was open at the time.
 */
#define WOLF_SPI_USER_SECTION_NONE		0x00u
#define WOLF_SPI_USER_SECTION_READ		0x01u
#define WOLF_SPI_USER_SECTION_WRITE		0x02u
#define WOLF_SPI_USER_SECTION_SEQ_READ		0x03u
#define WOLF_SPI_USER_SECTION_MUSIC_REFILL	0x10u
#define WOLF_SPI_USER_SECTION_SFX_CACHE_REFILL	0x11u
#define WOLF_SPI_USER_SECTION_SFX_SYNC_READ	0x12u
#define WOLF_SPI_USER_SECTION_SFX_TRIGGER_READ	0x13u
#define WOLF_SPI_USER_SECTION_RENDER_SPRITE_SEQ	0x20u
#define WOLF_SPI_USER_SECTION_RENDER_SPRITE_COL	0x21u
#define WOLF_SPI_USER_SECTION_RENDER_WEAPON_PAGE	0x22u
#define WOLF_SPI_USER_SECTION_PLATFORM_BITMAP	0x30u
#define WOLF_SPI_USER_SECTION_MAP_LEVEL_FILL	0x40u
#define WOLF_SPI_USER_SECTION_MAP_STREAM		0x41u
#define WOLF_SPI_USER_SECTION_MAP_SEEN_CLEAR	0x42u
#define WOLF_SPI_USER_SECTION_MAP_SEEN_MARK_RD	0x43u
#define WOLF_SPI_USER_SECTION_MAP_SEEN_MARK_WR	0x44u
#define WOLF_SPI_USER_SECTION_MAP_SEEN_QUERY	0x45u
#define WOLF_SPI_USER_SECTION_MENU_FACE_READ	0x50u
#define WOLF_SPI_USER_SECTION_PAK_COPY_WRITE	0x60u
#define WOLF_SPI_USER_SECTION_WORLD_CELL_READ	0x70u
#define WOLF_SPI_USER_SECTION_WORLD_CELL_WRITE	0x71u
#define WOLF_SPI_USER_SECTION_WORLD_SCAN		0x72u
#define WOLF_SPI_USER_SECTION_WORLD_ACTOR_CLEAR	0x73u
#define WOLF_SPI_USER_SECTION_WORLD_ITEM_CLEAR	0x74u
#define WOLF_SPI_USER_SECTION_WORLD_DOOR_CLEAR	0x75u
#define WOLF_SPI_USER_SECTION_WORLD_ACTOR_READ	0x76u
#define WOLF_SPI_USER_SECTION_WORLD_ACTOR_WRITE	0x77u
#define WOLF_SPI_USER_SECTION_WORLD_ITEM_READ	0x78u
#define WOLF_SPI_USER_SECTION_WORLD_ITEM_WRITE	0x79u
#define WOLF_SPI_USER_SECTION_WORLD_DOOR_READ	0x7au
#define WOLF_SPI_USER_SECTION_WORLD_DOOR_WRITE	0x7bu
#define WOLF_SPI_USER_SECTION_WORLD_ACTOR_SCAN	0x7cu
#define WOLF_SPI_USER_SECTION_NETWORK_READ	0x80u
#define WOLF_SPI_USER_SECTION_NETWORK_WRITE	0x81u

#define WOLF_SPI_VSYNC_CONSUMER_NONE		0x00u
#define WOLF_SPI_VSYNC_CONSUMER_MUSIC_REFILL	0x01u
#define WOLF_SPI_VSYNC_CONSUMER_SFX_PATCH	0x02u
#define WOLF_SPI_VSYNC_CONSUMER_SFX_TRIGGER	0x03u
#define WOLF_SPI_VSYNC_CONSUMER_VSYNC_GUARD	0x04u

#define WOLF_SPI_FAULT_NONE			0x00u
#define WOLF_SPI_FAULT_VSYNC_COLLISION		0x01u
#define WOLF_SPI_FAULT_USER_END_MISMATCH	0x02u
#define WOLF_SPI_FAULT_USER_UNDERFLOW		0x03u
#define WOLF_SPI_FAULT_USER_NEST_MISMATCH	0x04u
#define WOLF_SPI_FAULT_TRIGGER_DURING_USER_SPI	0x05u
#define WOLF_SPI_FAULT_VSYNC_SFX_CACHE_MISS	0x06u
#define WOLF_SPI_FAULT_VSYNC_BEGIN_OPEN		0x07u
#define WOLF_SPI_FAULT_RESET_DURING_USER_SPI	0x08u
#define WOLF_SPI_FAULT_RESET_DURING_VSYNC_SPI	0x09u

extern volatile uint8_t WolfSpi_userTransactionOpen;
extern volatile uint8_t WolfSpi_userTransactionSection;
extern volatile uint8_t WolfSpi_lastUserTransactionSection;
extern volatile uint8_t WolfSpi_vsyncBlockedConsumer;
extern volatile uint8_t WolfSpi_vsyncBlockedUserSection;
extern volatile uint16_t WolfSpi_vsyncBlockedCount;
extern volatile uint8_t WolfSpi_userTransactionUnderflow;
extern volatile uint8_t WolfSpi_faultCode;
extern volatile uint8_t WolfSpi_faultUserSection;
extern volatile uint8_t WolfSpi_faultExpectedSection;
extern volatile uint8_t WolfSpi_faultActualSection;
extern volatile uint8_t WolfSpi_faultVsyncConsumer;
extern volatile uint16_t WolfSpi_faultCount;
extern volatile uint8_t WolfSpi_resetCookieCode;
extern volatile uint8_t WolfSpi_resetCookieUserSection;
extern volatile uint8_t WolfSpi_resetCookieVsyncConsumer;

void WolfSpi_init(void);
uint8_t WolfSpi_getBankCount(void);

void WolfSpi_userTransactionBegin(uint8_t section);
void WolfSpi_userTransactionEnd(uint8_t section);
uint8_t WolfSpi_vsyncCanUseSpi(uint8_t consumer);
uint8_t WolfSpi_assertNoUserTransaction(uint8_t consumer);
uint8_t WolfSpi_isUserTransactionOpen(void);
uint8_t WolfSpi_getUserTransactionSection(void);
void WolfSpi_raiseFault(uint8_t code, uint8_t expectedSection, uint8_t actualSection, uint8_t consumer);
void WolfSpi_vsyncGuardCheck(void);
void WolfSpi_vsyncTransactionBegin(uint8_t consumer);
void WolfSpi_vsyncTransactionEnd(void);

void WolfSpi_read(uint8_t bank, uint16_t addr, void* dst, uint16_t len);
void WolfSpi_write(uint8_t bank, uint16_t addr, const void* src, uint16_t len);
void WolfSpi_readEx(uint8_t section, uint8_t bank, uint16_t addr, void* dst, uint16_t len);
void WolfSpi_writeEx(uint8_t section, uint8_t bank, uint16_t addr, const void* src, uint16_t len);
void WolfSpi_readUnsafe(uint8_t bank, uint16_t addr, void* dst, uint16_t len);
void WolfSpi_readGuardedUnsafe(uint8_t section, uint8_t bank, uint16_t addr, void* dst, uint16_t len);
void WolfSpi_writeUnsafe(uint8_t bank, uint16_t addr, const void* src, uint16_t len);
void WolfSpi_fill(uint8_t bank, uint16_t addr, uint8_t value, uint16_t len);
void WolfSpi_fillEx(uint8_t section, uint8_t bank, uint16_t addr, uint8_t value, uint16_t len);
void WolfSpi_waitVsyncSafe(uint16_t workCycles);

void WolfSpi_seqReadStartUnsafe(uint8_t bank, uint16_t addr);
void WolfSpi_seqReadStart(uint8_t bank, uint16_t addr, uint16_t expectedBytes);
void WolfSpi_seqReadStartEx(uint8_t section, uint8_t bank, uint16_t addr, uint16_t expectedBytes);
uint8_t WolfSpi_seqReadU8(void);
void WolfSpi_seqReadEnd(void);

#endif
