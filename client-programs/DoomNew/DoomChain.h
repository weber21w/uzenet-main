#ifndef DOOM_CHAIN_H
#define DOOM_CHAIN_H
#include <stdint.h>

/* Same fixed, header-bearing 60 KiB records as MegaBomber. */
#define DOOM_CHAIN_RECORD_BYTES 61952UL
#define DOOM_CHAIN_RECORD_SECTORS 121u
#define DOOM_CHAIN_LEVELS 6u
#define DOOM_CHAIN_CHILDREN 12u
/* Music is copied above 128 KiB of SPI RAM; 64 banks x 64 KiB = 4 MB. */
#define DOOM_MUSIC_MIN_BANKS 64u
#define DOOM_CHAIN_PREVIEW_ADDR 0x5c00u
#define DOOM_CHAIN_PREVIEW_BYTES 2688u
#define DOOM_CHAIN_PREVIEW_FRAMES 14u
#define DOOM_CHAIN_BSP_SPILL_ADDR 0x5000u
#define DOOM_CHAIN_EFFECTS_ADDR 0x4000u
#define DOOM_CHAIN_BOUNDS_ADDR 0xb000u
#define DOOM_CHAIN_BOUNDS_SLOT 4096u
#define DOOM_CHAIN_NODES_ADDR 0xc000u
#define DOOM_CHAIN_SEGS_ADDR 0xd400u

typedef struct __attribute__((packed)) {
    uint8_t level,link,bots,skill,limit,controls;
    uint8_t music,ram_banks;
} DoomChainState;

/* Diagnostics: 1 bootloader, 2 FAT init, 3 SPI RAM, 4 file, 5 seek,
 * 6 read, 7 child header/mailbox. Success is zero, except Attach (boolean). */
uint8_t DoomChainInit(DoomChainState *state);
uint8_t DoomChainAttach(DoomChainState *state,uint8_t target);
uint8_t DoomChainLoadAssets(DoomChainState *state);
uint8_t DoomChainBoot(const DoomChainState *state,uint8_t target);
uint8_t DoomChainMusicChoice(void);
uint8_t DoomChainRamBanks(void);
#endif
