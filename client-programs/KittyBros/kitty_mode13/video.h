#ifndef KITTY_MODE13_VIDEO_H
#define KITTY_MODE13_VIDEO_H
#include <stdint.h>
struct BgRestoreStruct { uint8_t *addr; uint8_t tileIndex; };
extern uint8_t vram[],ram_tiles[],palette[],free_tile_index;
extern struct BgRestoreStruct ram_tiles_restore[];
void RestoreBackground(void);
void KittyRestoreScanout(void);
void BlitSprite(uint8_t flags,uint8_t tile,int16_t x,int16_t y);
uint8_t GetTile(uint8_t x,uint8_t y);
void SetPalette(const uint8_t *colors,uint8_t count);
#endif
