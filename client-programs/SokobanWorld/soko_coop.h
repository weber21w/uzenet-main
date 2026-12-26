#ifndef SOKO_COOP_H
#define SOKO_COOP_H

#include <stdint.h>
#include <stdbool.h>
#include <uzebox.h>

#define COOP_LEVEL_COUNT      12u
#define COOP_RECORD_SIZE      128u
#define COOP_REGION_OFFSET    (29184UL + 42UL * 512UL) /* 50688: right after PCE5 audio */

/* Tile indices inside GameTiles[209..225] (30 + 225 = 255 <= 255) */
#define COOP_TILE_SWITCH_UP   209u
#define COOP_TILE_SWITCH_DN   210u
#define COOP_TILE_GATE_TOP    211u
#define COOP_TILE_GATE_BOT    212u
#define COOP_TILE_GATE_OPEN   213u
#define COOP_TILE_HEAVY       214u /* 214..217 */
#define COOP_TILE_P1          218u /* 218..221 */
#define COOP_TILE_P2          222u /* 222..225 */
#define COOP_TILE_ICE_BASE    76u  /* Theme 3 (South Pole) glossy ice floor 76..79 */

/* RAM-tile reservations (0 B static map/net BSS!) */
#define COOP_MAP_RAM_TILES    4u   /* ram_tiles[0..255]   -> coop_map[210] */
#define COOP_NET_RAM_TILES    6u   /* ram_tiles[256..383] -> SokoNetState (128 B) */

/* Lockstep 1-byte per-player input format (shared by Local 2P & UzeNet 2P) */
#define COOP_IN_UP            0x01u
#define COOP_IN_DOWN          0x02u
#define COOP_IN_LEFT          0x04u
#define COOP_IN_RIGHT         0x08u
#define COOP_IN_FAST          0x10u
#define COOP_IN_RETRY         0x20u
#define COOP_IN_NEXT          0x40u
#define COOP_IN_PREV          0x80u

/* Entry point called from Gui() when guistate == GCOOP */
void CoopMenu(void);

/* Shared helpers implemented in SOKOWRLD.c */
extern u8 tileset, spritecount, tracknum, guistate;
extern bool guijuststarted, musicoff, musicplaying;
extern unsigned int padstate, oldpadstate;
extern u16 pad1raw, pad2raw;
extern u8 ram_tiles[];

typedef struct { u8 x, y; const char *s; } UiText;

void FillPad(void);
void DrawMenu(u8 x, u8 y, u8 w, u8 h);
void DrawOpeningMenu(u8 x, u8 y, u8 w, u8 h, s8 speed);
void FillScreen(u8 t);
void ClearSprites(void);
void HideSprites(u8 start, u8 end);
void DrawSpriteTile(u8 x, u8 y, u8 f);
void DrawBgCrateSprite(u8 x, u8 y, u8 base);
void print(u8 x, u8 y, const char *string);
void printb(u8 x, u8 y, u8 val);
void SokoPrintPacked(const char *p);
void StartMusicTrack(u8 track);
void SokoWaitVsync(u8 frames);
void SokoFade(u8 speed, bool blocking, u8 dir);
void SokoDrawCursorCol(u8 x, u8 y0, u8 count, u8 sel);
bool SokoDataReadAt(uint32_t offset, void *dst, uint16_t len);
bool SokoDataReadSeq(void *dst, uint16_t len);
void SokoMusicStart(u8 song);
void SokoPlaySfx(u8 sfx);

/* Optional UzeNet hooks (implemented in net/soko_net.c in Step 3) */
u8   SokoNetConnect(void);              /* returns 1=P1 seat, 2=P2 seat, 0=cancelled/failed */
u8   SokoNetStep(u8 local_in, u8 *out0, u8 *out1); /* returns 1=got synced inputs, 2=waiting, 0=disconnected */
void SokoNetDisconnect(void);

#endif /* SOKO_COOP_H */
