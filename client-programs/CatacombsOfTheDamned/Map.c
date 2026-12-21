#include "Defines.h"
#include "Map.h"
#include "Game.h"
#include "FixedMath.h"
#include "Draw.h"
#include "Screen.h"
#include "Enemy.h"
#include "Font.h"
#include "SerialLink.h"

uint8_t Map_level[MAP_WIDTH * MAP_HEIGHT / 2];

#ifndef WITH_MINIMAP
#define WITH_MINIMAP 1
#endif

#define MAP_SEEN_CELLS (MAP_WIDTH * MAP_HEIGHT)
#define MAP_SEEN_BYTES ((MAP_SEEN_CELLS + 7) / 8)
#define MAP_SEEN_RADIUS 3
#define MAP_MINIMAP_ZOOM_MAX 2

#if WITH_MINIMAP
static uint8_t Map_seen[MAP_SEEN_BYTES];
#endif
static uint8_t Map_seenReady;
static uint8_t Map_lastSeenPlayerX = 0xff;
static uint8_t Map_lastSeenPlayerY = 0xff;
static uint8_t Map_minimapZoom;

static uint16_t Map_CellIndex(uint8_t x, uint8_t y){
	return ((uint16_t)y << 5) + x;
}

static bool Map_HasSeenStorageInternal(void){
#if WITH_MINIMAP
	return Map_seenReady != 0;
#else
	return false;
#endif
}

static uint8_t Map_ReadSeenByte(uint8_t byteIndex){
#if WITH_MINIMAP
	return Map_seen[byteIndex];
#else
	(void)byteIndex;
	return 0;
#endif
}

static void Map_WriteSeenByte(uint8_t byteIndex, uint8_t value){
#if WITH_MINIMAP
	Map_seen[byteIndex] = value;
#else
	(void)byteIndex;
	(void)value;
#endif
}

static void Map_SetSeenCell(uint8_t x, uint8_t y){
	uint16_t index;
	uint8_t byteIndex;
	uint8_t mask;
	uint8_t value;

	if(x >= MAP_WIDTH || y >= MAP_HEIGHT || !Map_HasSeenStorageInternal())
		return;

	index = Map_CellIndex(x, y);
	byteIndex = (uint8_t)(index >> 3);
	mask = (uint8_t)(1U << (index & 7));
	value = Map_ReadSeenByte(byteIndex);

	if((value & mask) == 0){
		value |= mask;
		Map_WriteSeenByte(byteIndex, value);
	}
}

static inline CellType Map_ReadPackedCellUnchecked(uint8_t x, uint8_t y){
	uint16_t index;
	uint8_t cellData;

	// MAP_WIDTH is 32, so y * MAP_WIDTH is a shift.
	index = ((uint16_t)y << 5) + x;
	cellData = Map_level[index >> 1];

	if(x & 1)
		return (CellType)(cellData >> 4);
	return (CellType)(cellData & 0x0f);
}

bool Map_IsBlocked(uint8_t x, uint8_t y){
	if(x >= MAP_WIDTH || y >= MAP_HEIGHT)
		return true;

	return Map_ReadPackedCellUnchecked(x, y) >= CELL_FIRST_COLLIDABLE;
}

bool Map_IsSolid(uint8_t x, uint8_t y){
	if(x >= MAP_WIDTH || y >= MAP_HEIGHT)
		return true;

	return Map_ReadPackedCellUnchecked(x, y) >= CELL_FIRST_SOLID;
}

const uint8_t *Map_GetPackedData(void){
	return Map_level;
}

uint8_t Map_GetSolidNeighborMask(uint8_t x, uint8_t y){
	uint8_t mask = 0;

	if(x == 0 || Map_ReadPackedCellUnchecked((uint8_t)(x - 1U), y) >= CELL_FIRST_SOLID)
		mask |= MAP_SOLID_LEFT;
	if(x + 1U >= MAP_WIDTH || Map_ReadPackedCellUnchecked((uint8_t)(x + 1U), y) >= CELL_FIRST_SOLID)
		mask |= MAP_SOLID_RIGHT;
	if(y == 0 || Map_ReadPackedCellUnchecked(x, (uint8_t)(y - 1U)) >= CELL_FIRST_SOLID)
		mask |= MAP_SOLID_UP;
	if(y + 1U >= MAP_HEIGHT || Map_ReadPackedCellUnchecked(x, (uint8_t)(y + 1U)) >= CELL_FIRST_SOLID)
		mask |= MAP_SOLID_DOWN;

	return mask;
}

CellType Map_GetCell(uint8_t x, uint8_t y){
	if(x >= MAP_WIDTH || y >= MAP_HEIGHT)
		return CELL_BRICK_WALL;

	return Map_ReadPackedCellUnchecked(x, y);
}

CellType Map_GetCellSafe(uint8_t x, uint8_t y){
	if(x >= MAP_WIDTH || y >= MAP_HEIGHT)
		return CELL_BRICK_WALL;

	return Map_ReadPackedCellUnchecked(x, y);
}

void Map_SetCell(uint8_t x, uint8_t y, CellType type){
	int index;
	uint8_t cellType;

	if(x >= MAP_WIDTH || y >= MAP_HEIGHT)
		return;

	index = (int)((((uint16_t)y << 5) + x) >> 1);
	cellType = (uint8_t)type;

	if(x & 1)
		Map_level[index] = (Map_level[index] & 0x0f) | (cellType << 4);
	else
		Map_level[index] = (Map_level[index] & 0xf0) | (cellType & 0x0f);
}

void Map_DebugDraw(void){
	uint8_t y;
	uint8_t x;

	for(y = 0; y < MAP_HEIGHT; y++){
		for(x = 0; x < MAP_WIDTH; x++){
			Screen_PutPixel(x, y, Map_GetCell(x, y) == CELL_BRICK_WALL ? 1 : 0);

			if(x == Renderer_camera.cellX && y == Renderer_camera.cellY && (Game_globalTickFrame & 8) != 0)
				Screen_PutPixel(x, y, 1);
		}
	}

	if((Game_globalTickFrame & 2) != 0){
		uint8_t n;
		for(n = 0; n < ENEMY_MANAGER_MAX_ENEMIES; n++){
			Enemy *enemy = &EnemyManager_enemies[n];
			if(Enemy_IsValid(enemy))
				Screen_SetPixelUnsafe(CELL_FROM_WORLD(enemy->entity.x), CELL_FROM_WORLD(enemy->entity.y));
		}
	}
}

bool Map_IsClearLine(int16_t x1, int16_t y1, int16_t x2, int16_t y2){
	int cellX1 = x1 / CELL_SIZE;
	int cellX2 = x2 / CELL_SIZE;
	int cellY1 = y1 / CELL_SIZE;
	int cellY2 = y2 / CELL_SIZE;
	int xdist = ABS(cellX2 - cellX1);
	int partial, delta;
	int deltafrac;
	int xfrac, yfrac;
	int xstep, ystep;
	int32_t ltemp;
	int x, y;

	if(xdist > 0){
		if(cellX2 > cellX1){
			partial = (CELL_SIZE * (cellX1 + 1) - x1);
			xstep = 1;
		}else{
			partial = (x1 - CELL_SIZE * cellX1);
			xstep = -1;
		}

		deltafrac = ABS(x2 - x1);
		delta = y2 - y1;
		ltemp = ((int32_t)delta * CELL_SIZE) / deltafrac;
		if(ltemp > 0x7fffL)
			ystep = 0x7fff;
		else if(ltemp < -0x7fffL)
			ystep = -0x7fff;
		else
			ystep = ltemp;
		yfrac = y1 + (((int32_t)ystep * partial) / CELL_SIZE);

		x = cellX1 + xstep;
		cellX2 += xstep;
		do{
			y = yfrac / CELL_SIZE;
			yfrac += ystep;
			if(Map_IsSolid((uint8_t)x, (uint8_t)y))
				return false;
			x += xstep;
		}while(x != cellX2);
	}

	if(ABS(cellY2 - cellY1) > 0){
		if(cellY2 > cellY1){
			partial = (CELL_SIZE * (cellY1 + 1) - y1);
			ystep = 1;
		}else{
			partial = (y1 - CELL_SIZE * cellY1);
			ystep = -1;
		}

		deltafrac = ABS(y2 - y1);
		delta = x2 - x1;
		ltemp = ((int32_t)delta * CELL_SIZE) / deltafrac;
		if(ltemp > 0x7fffL)
			xstep = 0x7fff;
		else if(ltemp < -0x7fffL)
			xstep = -0x7fff;
		else
			xstep = ltemp;
		xfrac = x1 + (((int32_t)xstep * partial) / CELL_SIZE);

		y = cellY1 + ystep;
		cellY2 += ystep;
		do{
			x = xfrac / CELL_SIZE;
			xfrac += xstep;
			if(Map_IsSolid((uint8_t)x, (uint8_t)y))
				return false;
			y += ystep;
		}while(y != cellY2);
	}

	return true;
}

void Map_DrawMinimap(void){
	const uint8_t minimapWidth = 24;
	const uint8_t minimapHeight = 18;
	const uint8_t minimapX = 0;
	const uint8_t minimapY = 0;
	uint8_t playerCellX = CELL_FROM_WORLD(Game_GetLocalPlayer()->entity.x);
	uint8_t playerCellY = CELL_FROM_WORLD(Game_GetLocalPlayer()->entity.y);
	uint8_t startCellX = playerCellX - minimapWidth / 2;
	uint8_t startCellY = playerCellY - minimapHeight / 2;
	uint8_t outX = minimapX;
	uint8_t cellX = startCellX;
	uint8_t x;

	for(x = 0; x < minimapWidth; x++){
		uint8_t outY = minimapY;
		uint8_t cellY = startCellY;
		uint8_t y;

		for(y = 0; y < minimapHeight; y++){
			if(cellX == playerCellX && cellY == playerCellY)
				Screen_PutPixel(outX, outY, (Game_globalTickFrame & 3) ? COLOUR_BLACK : COLOUR_WHITE);
			else
				Screen_PutPixel(outX, outY, cellX < MAP_WIDTH && cellY < MAP_HEIGHT && Map_IsSolid(cellX, cellY) ? COLOUR_BLACK : COLOUR_WHITE);
			outY++;
			cellY++;
		}
		outX++;
		cellX++;
	}
}

void Map_InitSeenStorage(void){
#if WITH_MINIMAP
	Map_seenReady = 1;
#else
	Map_seenReady = 0;
#endif
	Map_lastSeenPlayerX = 0xff;
	Map_lastSeenPlayerY = 0xff;
}

bool Map_HasSeenStorage(void){
	return Map_HasSeenStorageInternal();
}

void Map_ResetMinimapZoom(void){
	Map_minimapZoom = 0;
}

uint8_t Map_GetMinimapZoom(void){
	return Map_minimapZoom;
}

void Map_ZoomMinimapIn(void){
	if(Map_minimapZoom < MAP_MINIMAP_ZOOM_MAX)
		Map_minimapZoom++;
}

void Map_ZoomMinimapOut(void){
	if(Map_minimapZoom > 0)
		Map_minimapZoom--;
}

void Map_ClearSeen(void){
	Map_lastSeenPlayerX = 0xff;
	Map_lastSeenPlayerY = 0xff;

#if WITH_MINIMAP
	if(!Map_HasSeenStorageInternal())
		return;

	memset(Map_seen, 0, sizeof(Map_seen));
#endif
}

void Map_UpdateSeenAroundPlayer(void){
	Player *player;
	uint8_t px;
	uint8_t py;
	int8_t dx;
	int8_t dy;

	if(!Map_HasSeenStorageInternal())
		return;

	player = Game_GetLocalPlayer();
	px = CELL_FROM_WORLD(player->entity.x);
	py = CELL_FROM_WORLD(player->entity.y);

	if(px == Map_lastSeenPlayerX && py == Map_lastSeenPlayerY)
		return;

	Map_lastSeenPlayerX = px;
	Map_lastSeenPlayerY = py;

	for(dy = -MAP_SEEN_RADIUS; dy <= MAP_SEEN_RADIUS; dy++){
		for(dx = -MAP_SEEN_RADIUS; dx <= MAP_SEEN_RADIUS; dx++){
			uint8_t x = (uint8_t)(px + dx);
			uint8_t y = (uint8_t)(py + dy);

			if(x < MAP_WIDTH && y < MAP_HEIGHT)
				Map_SetSeenCell(x, y);
		}
	}
}

static uint8_t Map_GetMinimapViewWidth(void){
	if(Map_minimapZoom == 0)
		return MAP_WIDTH;
	if(Map_minimapZoom == 1)
		return MAP_WIDTH;
	return 16;
}

static uint8_t Map_GetMinimapViewHeight(void){
	if(Map_minimapZoom == 0)
		return MAP_HEIGHT;
	return 12;
}

static uint8_t Map_GetMinimapCellWidth(void){
	if(Map_minimapZoom < 2)
		return 4;
	return 8;
}

static uint8_t Map_GetMinimapCellHeight(void){
	if(Map_minimapZoom == 0)
		return 2;
	return 4;
}

static uint8_t Map_GetMinimapStart(uint8_t playerCell, uint8_t viewCells, uint8_t mapCells){
	int16_t start;
	uint8_t maxStart;

	if(viewCells >= mapCells)
		return 0;

	start = (int16_t)playerCell - (int16_t)(viewCells >> 1);
	if(start < 0)
		return 0;

	maxStart = (uint8_t)(mapCells - viewCells);
	if(start > maxStart)
		return maxStart;

	return (uint8_t)start;
}

static void Map_DrawCellBlock(uint8_t sx, uint8_t sy, uint8_t width, uint8_t height, uint8_t colour){
	uint8_t px;
	uint8_t py;

	for(py = 0; py < height; py++){
		for(px = 0; px < width; px++)
			Screen_PutPixel((uint8_t)(sx + px), (uint8_t)(sy + py), colour);
	}
}

static void Map_DrawCellDot(uint8_t sx, uint8_t sy, uint8_t width, uint8_t height){
	Screen_PutPixel((uint8_t)(sx + (width >> 1)), (uint8_t)(sy + (height >> 1)), COLOUR_WHITE);
}

static void Map_DrawCellMarker(uint8_t sx, uint8_t sy, uint8_t width, uint8_t height){
	uint8_t cx = (uint8_t)(sx + (width >> 1));
	uint8_t cy = (uint8_t)(sy + (height >> 1));

	Screen_PutPixel(cx, cy, COLOUR_WHITE);
	if(width > 2){
		Screen_PutPixel((uint8_t)(cx - 1), cy, COLOUR_WHITE);
		Screen_PutPixel((uint8_t)(cx + 1), cy, COLOUR_WHITE);
	}
	if(height > 2){
		Screen_PutPixel(cx, (uint8_t)(cy - 1), COLOUR_WHITE);
		Screen_PutPixel(cx, (uint8_t)(cy + 1), COLOUR_WHITE);
	}
}

static void Map_PutPixelClipped(int16_t x, int16_t y){
	if((uint16_t)x >= DISPLAY_WIDTH || (uint16_t)y >= DISPLAY_HEIGHT)
		return;

	Screen_SetPixelUnsafe((uint8_t)x, (uint8_t)y);
}

static void Map_DrawLineClipped(int16_t x0, int16_t y0, int16_t x1, int16_t y1){
	int16_t dx;
	int16_t dy;
	int16_t sx;
	int16_t sy;
	int16_t err;

	dx = ABS(x1 - x0);
	dy = -ABS(y1 - y0);
	sx = x0 < x1 ? 1 : -1;
	sy = y0 < y1 ? 1 : -1;
	err = dx + dy;

	while(1){
		int16_t e2;

		Map_PutPixelClipped(x0, y0);
		if(x0 == x1 && y0 == y1)
			break;

		e2 = err << 1;
		if(e2 >= dy){
			err += dy;
			x0 += sx;
		}
		if(e2 <= dx){
			err += dx;
			y0 += sy;
		}
	}
}

static void Map_DrawPlayerArrow(int16_t cx, int16_t cy, uint8_t angle){
	static const int8_t dirX[8] PROGMEM = { 1, 1, 0,-1,-1,-1, 0, 1 };
	static const int8_t dirY[8] PROGMEM = { 0, 1, 1, 1, 0,-1,-1,-1 };
	uint8_t sector;
	int8_t fx;
	int8_t fy;
	int8_t lx;
	int8_t ly;
	int16_t tipX;
	int16_t tipY;
	int16_t baseX;
	int16_t baseY;

	sector = (uint8_t)((angle + 16) >> 5) & 7;
	fx = (int8_t)pgm_read_byte(&dirX[sector]);
	fy = (int8_t)pgm_read_byte(&dirY[sector]);
	lx = (int8_t)-fy;
	ly = fx;

	tipX = cx + (int16_t)fx * 5;
	tipY = cy + (int16_t)fy * 4;
	baseX = cx - (int16_t)fx * 3;
	baseY = cy - (int16_t)fy * 3;

	Map_DrawLineClipped(tipX, tipY, baseX + (int16_t)lx * 3, baseY + (int16_t)ly * 2);
	Map_DrawLineClipped(tipX, tipY, baseX - (int16_t)lx * 3, baseY - (int16_t)ly * 2);
}

void Map_DrawSeenMinimap(void){
	Player *player;
	uint8_t playerCellX;
	uint8_t playerCellY;
	uint8_t viewWidth;
	uint8_t viewHeight;
	uint8_t cellWidth;
	uint8_t cellHeight;
	uint8_t startCellX;
	uint8_t startCellY;
	uint8_t x;
	uint8_t y;
	uint8_t sy;

	Screen_Fill(COLOUR_BLACK);

	if(!Map_HasSeenStorageInternal()){
		Font_PrintString(PSTR("NO MAP"), 3, 52, COLOUR_WHITE);
		return;
	}

	player = Game_GetLocalPlayer();
	playerCellX = CELL_FROM_WORLD(player->entity.x);
	playerCellY = CELL_FROM_WORLD(player->entity.y);
	viewWidth = Map_GetMinimapViewWidth();
	viewHeight = Map_GetMinimapViewHeight();
	cellWidth = Map_GetMinimapCellWidth();
	cellHeight = Map_GetMinimapCellHeight();
	startCellX = Map_GetMinimapStart(playerCellX, viewWidth, MAP_WIDTH);
	startCellY = Map_GetMinimapStart(playerCellY, viewHeight, MAP_HEIGHT);

	sy = 0;
	for(y = 0; y < viewHeight; y++){
		uint8_t sx = 0;
		uint8_t cellY = (uint8_t)(startCellY + y);
		uint8_t seenBits = 0;
		uint8_t byteColumn = 0xff;

		for(x = 0; x < viewWidth; x++){
			uint8_t cellX = (uint8_t)(startCellX + x);
			CellType cell;

			if((cellX >> 3) != byteColumn){
				byteColumn = cellX >> 3;
				seenBits = Map_ReadSeenByte((uint8_t)(((uint16_t)cellY << 2) + byteColumn));
			}

			if((seenBits & (uint8_t)(1U << (cellX & 7))) == 0){
				sx = (uint8_t)(sx + cellWidth);
				continue;
			}

			cell = Map_GetCell(cellX, cellY);
			if(cell >= CELL_FIRST_SOLID){
				Map_DrawCellBlock(sx, sy, cellWidth, cellHeight, COLOUR_WHITE);
			}else if(cell == CELL_EXIT || cell == CELL_ENTRANCE){
				Map_DrawCellMarker(sx, sy, cellWidth, cellHeight);
			}else{
				Map_DrawCellDot(sx, sy, cellWidth, cellHeight);
			}
			sx = (uint8_t)(sx + cellWidth);
		}
		sy = (uint8_t)(sy + cellHeight);
	}

	if(Game_IsMultiplayer() && Game_PlayerIsActive(Game_localPlayerId ^ 1) && (Game_globalTickFrame & 8) != 0){
		Player *remotePlayer = Game_GetRemotePlayer();
		uint8_t remoteCellX = CELL_FROM_WORLD(remotePlayer->entity.x);
		uint8_t remoteCellY = CELL_FROM_WORLD(remotePlayer->entity.y);

		if(remoteCellX >= startCellX && remoteCellX < (uint8_t)(startCellX + viewWidth) &&
				remoteCellY >= startCellY && remoteCellY < (uint8_t)(startCellY + viewHeight)){
			uint8_t remoteScreenX = (uint8_t)(((uint8_t)(remoteCellX - startCellX) * cellWidth) + (cellWidth >> 1));
			uint8_t remoteScreenY = (uint8_t)(((uint8_t)(remoteCellY - startCellY) * cellHeight) + (cellHeight >> 1));
			Map_DrawPlayerArrow(remoteScreenX, remoteScreenY, remotePlayer->angle);
		}
	}

	if(playerCellX >= startCellX && playerCellX < (uint8_t)(startCellX + viewWidth) &&
			playerCellY >= startCellY && playerCellY < (uint8_t)(startCellY + viewHeight)){
		uint8_t playerScreenX = (uint8_t)(((uint8_t)(playerCellX - startCellX) * cellWidth) + (cellWidth >> 1));
		uint8_t playerScreenY = (uint8_t)(((uint8_t)(playerCellY - startCellY) * cellHeight) + (cellHeight >> 1));
		Map_DrawPlayerArrow(playerScreenX, playerScreenY, player->angle);
	}

	Font_PrintString(PSTR("ZOOM L/R"), 6, 0, COLOUR_WHITE);
	Font_PrintInt((uint8_t)(Map_minimapZoom + 1), 6, 34, COLOUR_WHITE);
	Font_PrintString(PSTR("HP"), 6, 46, COLOUR_WHITE);
	Font_PrintInt(player->hp, 6, 58, COLOUR_WHITE);
	Font_PrintString(PSTR("MP"), 6, 78, COLOUR_WHITE);
	Font_PrintInt(player->mana, 6, 90, COLOUR_WHITE);
	Font_PrintString(PSTR("F"), 6, 108, COLOUR_WHITE);
	Font_PrintInt(Game_floor, 6, 116, COLOUR_WHITE);

	if(Game_IsSerialMultiplayer()){
		uint8_t pingFrames = SerialLink_GetApproxPingFrames();
		uint16_t pingMs = (uint16_t)pingFrames * 33;
		Font_PrintString(PSTR("PING"), 7, 34, COLOUR_WHITE);
		Font_PrintInt(pingMs, 7, 56, COLOUR_WHITE);
		Font_PrintString(PSTR("MS"), 7, 76, COLOUR_WHITE);
	}
}
