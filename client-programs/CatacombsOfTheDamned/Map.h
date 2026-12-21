#ifndef MAP_H
#define MAP_H

#include "Defines.h"

typedef enum CellType
{
	CELL_EMPTY = 0,
	CELL_MONSTER,
	CELL_TORCH,
	CELL_ENTRANCE,
	CELL_EXIT,
	CELL_POTION,
	CELL_COINS,
	CELL_CROWN,
	CELL_SCROLL,
	CELL_CHEST_OPENED,
	CELL_URN,
	CELL_CHEST,
	CELL_SIGN,
	CELL_BRICK_WALL,
	CELL_FIRST_COLLIDABLE = CELL_URN,
	CELL_FIRST_SOLID = CELL_BRICK_WALL
} CellType;

#define MAP_WIDTH 32
#define MAP_HEIGHT 24
extern uint8_t Map_level[MAP_WIDTH * MAP_HEIGHT / 2];

#define MAP_SOLID_LEFT  0x01
#define MAP_SOLID_RIGHT 0x02
#define MAP_SOLID_UP    0x04
#define MAP_SOLID_DOWN  0x08

bool Map_IsSolid(uint8_t x, uint8_t y);
const uint8_t *Map_GetPackedData(void);
uint8_t Map_GetSolidNeighborMask(uint8_t x, uint8_t y);
bool Map_IsBlocked(uint8_t x, uint8_t y);
static inline bool Map_IsBlockedAtWorldPosition(int16_t x, int16_t y){
	return Map_IsBlocked((uint8_t)(x >> 8), (uint8_t)(y >> 8));
}
CellType Map_GetCell(uint8_t x, uint8_t y);
CellType Map_GetCellSafe(uint8_t x, uint8_t y);
void Map_SetCell(uint8_t x, uint8_t y, CellType cellType);
void Map_DebugDraw(void);
void Map_DrawMinimap(void);
void Map_InitSeenStorage(void);
bool Map_HasSeenStorage(void);
void Map_ClearSeen(void);
void Map_UpdateSeenAroundPlayer(void);
void Map_DrawSeenMinimap(void);
void Map_ResetMinimapZoom(void);
void Map_ZoomMinimapIn(void);
void Map_ZoomMinimapOut(void);
uint8_t Map_GetMinimapZoom(void);
bool Map_IsClearLine(int16_t x1, int16_t y1, int16_t x2, int16_t y2);

#endif
