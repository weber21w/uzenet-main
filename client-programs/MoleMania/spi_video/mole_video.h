#pragma once
#include <stdint.h>
#include <stdbool.h>
#ifndef OFF_SCREEN
#define OFF_SCREEN 160
#endif

struct MoleSprite { uint8_t x, y, tileIndex, flags; };
extern struct MoleSprite mole_sprites[32];
extern volatile uint8_t live_enabled, live_busy, live_missed, live_error, live_count, live_peak;
extern volatile uint16_t live_frames, live_updates;
extern volatile uint8_t live_stack_free;

uint8_t MoleVideoInit(void);
void MoleVideoErrorScreen(void);
void MoleVideoBegin(void);
void MoleVideoPresent(void);
void MoleVideoScene(uint8_t scene);
void MoleVideoTransition(void);
void MoleVideoSetTile(uint8_t x, uint8_t y, uint8_t tile);
void MoleVideoFieldRow(uint8_t y,const uint8_t *kinds,const uint8_t *stamps);
/* 0: same as last time, 1: different, 2: nothing of this scene is drawn yet. */
uint8_t MoleVideoChanged(uint8_t scene,uint8_t offset,const void *state,uint8_t size);
/* At least 256 bytes that are free between MoleVideoBegin and MoleVideoPresent
 * in scenes that keep their actor cells (every VS scene). */
uint8_t *MoleVideoScratch(void);
void MoleVideoPreserveScene(void);
/* Cells of the last picture still waiting for a later field. */
uint8_t MoleVideoPending(void);
void MoleVideoRestoreRow(uint8_t row);
uint8_t MoleVideoGetTile(uint8_t x, uint8_t y);
uint8_t MoleVideoData(uint16_t offset);
void MoleVideoDataRead(uint16_t offset,void *target,uint8_t size);
void MoleVideoMoveSprite(uint8_t start, uint8_t x, uint8_t y, uint8_t w, uint8_t h);
void MoleVideoSprites(bool visible);

#define sprites mole_sprites
#define SetTile MoleVideoSetTile
#define GetTile MoleVideoGetTile
#define MoveSprite MoleVideoMoveSprite
#define SetSpriteVisibility MoleVideoSprites
#define SetSpritesTileTable(table) ((void)(table))
