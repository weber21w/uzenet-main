#include "MapGenerator.h"
#include "Map.h"
#include "FixedMath.h"
#include "Enemy.h"
#include "Game.h"
#include "Sounds.h"

typedef struct NeighbourInfo{
	union{
		uint8_t mask;
		struct{
			bool hasNorth : 1;
			bool hasEast : 1;
			bool hasSouth : 1;
			bool hasWest : 1;
			bool canDemolishNorth : 1;
			bool canDemolishEast : 1;
			bool canDemolishSouth : 1;
			bool canDemolishWest : 1;
		};
	};
	uint8_t count;
}NeighbourInfo;

static bool NeighbourInfo_IsCorner(const NeighbourInfo *info){
	if(info->count != 2)
		return false;
	if(info->hasNorth && info->hasEast)
		return true;
	if(info->hasEast && info->hasSouth)
		return true;
	if(info->hasSouth && info->hasWest)
		return true;
	if(info->hasWest && info->hasNorth)
		return true;
	return false;
}

static uint8_t MapGenerator_GetDistanceToCellType(uint8_t x, uint8_t y, CellType cellType){
	uint8_t ringWidth = 3;

	for(uint8_t offset = 1; offset < MAP_WIDTH; offset++){
		for(uint8_t i = 0; i < ringWidth; i++){
			if(Map_GetCellSafe(x - offset + i, y - offset) == cellType){
				return offset;
			}
			if(Map_GetCellSafe(x - offset + i, y + offset) == cellType){
				return offset;
			}
			if(Map_GetCellSafe(x - offset, y - offset + i) == cellType){
				return offset;
			}
			if(Map_GetCellSafe(x + offset, y - offset + i) == cellType){
				return offset;
			}
		}

		ringWidth += 2;
	}

	return 0xff;
}

static NeighbourInfo MapGenerator_GetCellNeighbourInfo(uint8_t x, uint8_t y){
	NeighbourInfo result;

	result.count = 0;
	result.mask = 0;

	if(Map_IsSolid(x, y - 1)){
		result.hasNorth = true;
		result.count++;
	}
	if(Map_IsSolid(x + 1, y)){
		result.hasEast = true;
		result.count++;
	}
	if(Map_IsSolid(x, y + 1)){
		result.hasSouth = true;
		result.count++;
	}
	if(Map_IsSolid(x - 1, y)){
		result.hasWest = true;
		result.count++;
	}

	return result;
}

static NeighbourInfo MapGenerator_GetRoomNeighbourMask(uint8_t x, uint8_t y, uint8_t w, uint8_t h){
	NeighbourInfo result;
	result.mask = 0;
	result.count = 0;

	result.canDemolishNorth = y > 1;
	result.canDemolishWest = x > 1;
	result.canDemolishEast = x + w + 1 < MAP_WIDTH - 1;
	result.canDemolishSouth = y + h + 1 < MAP_HEIGHT - 1;

	// Don't demolish walls if the neighbouring room has the same wall length
	if(Map_GetCell(x - 1, y - 2) != CELL_EMPTY && Map_GetCell(x + w, y - 2) != CELL_EMPTY){
		result.canDemolishNorth = false;
	}
	if(Map_GetCell(x - 2, y - 1) != CELL_EMPTY && Map_GetCell(x - 2, y + h) != CELL_EMPTY){
		result.canDemolishWest = false;
	}
	if(Map_GetCell(x + w + 1, y - 1) != CELL_EMPTY && Map_GetCell(x + w, y + h + 1) != CELL_EMPTY){
		result.canDemolishEast = false;
	}
	if(Map_GetCell(x - 1, y + h + 1) != CELL_EMPTY && Map_GetCell(x + w, y + h + 1) != CELL_EMPTY){
		result.canDemolishSouth = false;
	}

	// Don't demolish wall if this will leave an unattached wall
	if(Map_GetCell(x - 1, y - 2) == CELL_EMPTY && Map_GetCell(x - 2, y - 1) == CELL_EMPTY){
		result.canDemolishNorth = false;
		result.canDemolishWest = false;
	}
	if(Map_GetCell(x + w, y - 2) == CELL_EMPTY && Map_GetCell(x + w + 1, y - 1) == CELL_EMPTY){
		result.canDemolishNorth = false;
		result.canDemolishEast = false;
	}
	if(Map_GetCell(x + w, y + h + 1) == CELL_EMPTY && Map_GetCell(x + w + 1, y + h) == CELL_EMPTY){
		result.canDemolishSouth = false;
		result.canDemolishEast = false;
	}
	if(Map_GetCell(x - 1, y + h + 1) == CELL_EMPTY && Map_GetCell(x - 2, y + h) == CELL_EMPTY){
		result.canDemolishSouth = false;
		result.canDemolishWest = false;
	}

	bool hasNorthWall = Map_GetCell(x, y - 1) != CELL_EMPTY && Map_GetCell(x + w - 1, y - 1) != CELL_EMPTY;
	bool hasEastWall = Map_GetCell(x + w, y) != CELL_EMPTY && Map_GetCell(x + w, y + h - 1) != CELL_EMPTY;
	bool hasSouthWall = Map_GetCell(x, y + h) != CELL_EMPTY && Map_GetCell(x + w - 1, y + h) != CELL_EMPTY;
	bool hasWestWall = Map_GetCell(x - 1, y) != CELL_EMPTY && Map_GetCell(x - 1, y + h - 1) != CELL_EMPTY;

	if(!hasNorthWall){
		result.canDemolishNorth = false;
		result.canDemolishEast = false;
		result.canDemolishWest = false;
	}
	if(!hasEastWall){
		result.canDemolishNorth = false;
		result.canDemolishEast = false;
		result.canDemolishSouth = false;
	}
	if(!hasSouthWall){
		result.canDemolishEast = false;
		result.canDemolishSouth = false;
		result.canDemolishWest = false;
	}
	if(!hasWestWall){
		result.canDemolishNorth = false;
		result.canDemolishSouth = false;
		result.canDemolishWest = false;
	}

	for(int i = x; i < x + w; i++){
		if(Map_GetCell(i, y - 1) == CELL_EMPTY){
			result.hasNorth = true;
			result.count++;
		}
		if(Map_GetCell(i, y + h) == CELL_EMPTY){
			result.hasSouth = true;
			result.count++;
		}

		// Don't demolish wall if there is an intersecting wall attached
		if(y > 1 && Map_GetCell(i, y - 2) != CELL_EMPTY){
			result.canDemolishNorth = false;
		}
		if(y + h + 1 < MAP_HEIGHT - 1 && Map_GetCell(i, y + h + 1) != CELL_EMPTY){
			result.canDemolishSouth = false;
		}
	}
	for(int j = y; j < y + h; j++){
		if(Map_GetCell(x - 1, j) == CELL_EMPTY){
			result.hasWest = true;
			result.count++;
		}
		if(Map_GetCell(x + w, j) == CELL_EMPTY){
			result.hasEast = true;
			result.count++;
		}

		// Don't demolish wall if there is an intersecting wall attached
		if(x > 1 && Map_GetCell(x - 2, j) != CELL_EMPTY){
			result.canDemolishWest = false;
		}
		if(x + w + 1 < MAP_WIDTH - 1 && Map_GetCell(x + w + 1, j) != CELL_EMPTY){
			result.canDemolishEast = false;
		}
	}

	return result;
}

static void MapGenerator_SplitMap(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t doorX, uint8_t doorY){
	const int minRoomSize = 3;
	const int maxRoomSize = 8;
	const uint16_t demolishWallChance = 20U;

	if(doorX != 0 && doorY != 0){
		Map_SetCell(doorX, doorY, CELL_EMPTY);
	}

	bool splitVertical = false;
	bool splitHorizontal = false;

	if(w > maxRoomSize || h > maxRoomSize){ //w * h > maxFloorSpace{
		if(w < h){
			splitVertical = true;
		}else{
			splitHorizontal = true;
		}
	}

	if(splitVertical){
		uint8_t splitSize;
		uint8_t splitAttempts = 255;
		do{
			splitSize = (Game_GetRandom() % (h - 2 * minRoomSize)) + minRoomSize;
			splitAttempts--;
		}while(splitAttempts > 0 && (Map_GetCell(x - 1, y + splitSize) == CELL_EMPTY || Map_GetCell(x + w, y + splitSize) == CELL_EMPTY
			|| Map_GetCell(x - 1, y + splitSize - 1) == CELL_EMPTY || Map_GetCell(x + w, y + splitSize - 1) == CELL_EMPTY
			|| Map_GetCell(x - 1, y + splitSize + 1) == CELL_EMPTY || Map_GetCell(x + w, y + splitSize + 1) == CELL_EMPTY));

		if(splitAttempts > 0)
		{
			uint8_t splitDoorX = x + (Game_GetRandom() % (w - 2)) + 1;
			uint8_t splitDoorY = y + splitSize;

			for(uint8_t i = x; i < x + w; i++)
			{
				Map_SetCell(i, y + splitSize, CELL_BRICK_WALL);
			}

			MapGenerator_SplitMap(x, y + splitSize + 1, w, h - splitSize - 1, splitDoorX, splitDoorY);
			MapGenerator_SplitMap(x, y, w, splitSize, splitDoorX, splitDoorY);
			return;
		}
	}else if(splitHorizontal){
		uint8_t splitSize;
		uint8_t splitAttempts = 255;
		do{
			splitSize = (Game_GetRandom() % (w - 2 * minRoomSize)) + minRoomSize;
			splitAttempts--;
		}while(splitAttempts > 0 && (Map_GetCell(x + splitSize, y - 1) == CELL_EMPTY || Map_GetCell(x + splitSize, y + h) == CELL_EMPTY
			|| Map_GetCell(x + splitSize - 1, y - 1) == CELL_EMPTY || Map_GetCell(x + splitSize - 1, y + h) == CELL_EMPTY
			|| Map_GetCell(x + splitSize + 1, y - 1) == CELL_EMPTY || Map_GetCell(x + splitSize + 1, y + h) == CELL_EMPTY));

		if(splitAttempts > 0){
			uint8_t splitDoorX = x + splitSize;
			uint8_t splitDoorY = y + (Game_GetRandom() % (h - 2)) + 1;

			for(uint8_t j = y; j < y + h; j++)
			{
				Map_SetCell(x + splitSize, j, CELL_BRICK_WALL);
			}

			MapGenerator_SplitMap(x + splitSize + 1, y, w - splitSize - 1, h, splitDoorX, splitDoorY);
			MapGenerator_SplitMap(x, y, splitSize, h, splitDoorX, splitDoorY);
			return;
		}
	}

	{
		NeighbourInfo neighbours = MapGenerator_GetRoomNeighbourMask(x, y, w, h);

		if(neighbours.canDemolishNorth && (Game_GetRandom() % 100) < demolishWallChance){
			for(int i = 0; i < w; i++){
				Map_SetCell(x + i, y - 1, CELL_EMPTY);
			}
		}
		else if(neighbours.canDemolishWest && (Game_GetRandom() % 100) < demolishWallChance){
			for(int j = 0; j < h; j++){
				Map_SetCell(x - 1, y + j, CELL_EMPTY);
			}
		}
		else if(neighbours.canDemolishSouth && (Game_GetRandom() % 100) < demolishWallChance){
			for(int i = 0; i < w; i++){
				Map_SetCell(x + i, y + h, CELL_EMPTY);
			}
		}else if(neighbours.canDemolishEast && (Game_GetRandom() % 100) < demolishWallChance){
			for(int j = 0; j < h; j++){
				Map_SetCell(x + w, y + j, CELL_EMPTY);
			}
		}

		// Add decorations
		{
			// Add four cornering columns
			if(w == h && w >= 7 && h >= 7){
				Map_SetCell(x + 1, y + 1, CELL_BRICK_WALL);
				Map_SetCell(x + w - 2, y + 1, CELL_BRICK_WALL);
				Map_SetCell(x + w - 2, y + h - 2, CELL_BRICK_WALL);
				Map_SetCell(x + 1, y + h - 2, CELL_BRICK_WALL);
			}
		}
	}
}

void MapGenerator_Generate(){
	uint8_t playerStartX = 1;
	uint8_t playerStartY = 1;

	for(int y = 0; y < MAP_HEIGHT; y++){
		for(int x = 0; x < MAP_WIDTH; x++){
			bool isEdge = x == 0 || y == 0 || x == MAP_WIDTH - 1 || y == MAP_HEIGHT - 1;
			Map_SetCell(x, y, isEdge ? CELL_BRICK_WALL : CELL_EMPTY);
		}
	}

	MapGenerator_SplitMap(1, 1, MAP_WIDTH - 2, MAP_HEIGHT - 2, 0, 0);

	// Find any big open spaces
	{
		bool hasOpenSpaces = true;

		while(hasOpenSpaces){
			hasOpenSpaces = false;

			uint8_t x = 0, y = 0, space = 0;

			for(uint8_t i = 1; i < MAP_WIDTH - 1; i++){
				for(uint8_t j = 0; j < MAP_HEIGHT - 1; j++){
					bool foundWall = false;

					for(uint8_t k = 0; k < MAP_HEIGHT && !foundWall; k++){
						for(uint8_t u = 0; u < k && !foundWall; u++){
							for(uint8_t v = 0; v < k && !foundWall; v++){
								if(Map_GetCellSafe(i + u, j + v) != CELL_EMPTY){
									foundWall = true;
								}
							}
						}

						if(!foundWall && k > space){
							space = k;
							x = i;
							y = j;
						}
					}
				}
				Sounds_PumpStream();
			}

			if(space > 6){
				hasOpenSpaces = true;

				// Stick a donut in the middle
				for(uint8_t n = 2; n < space - 2; n++){
					Map_SetCell(x + n, y + 2, CELL_BRICK_WALL);
					Map_SetCell(x + 2, y + n, CELL_BRICK_WALL);
					Map_SetCell(x + n, y + space - 3, CELL_BRICK_WALL);
					Map_SetCell(x + space - 3, y + n, CELL_BRICK_WALL);
				}
			}
		}
	}

	// Add torches
	{
		uint8_t attempts = 255;
		uint8_t toSpawn = 64;
		uint8_t minSpacing = 3;

		while(attempts > 0 && toSpawn > 0){
			uint8_t x = Game_GetRandom() % MAP_WIDTH;
			uint8_t y = Game_GetRandom() % MAP_HEIGHT;

			if(Map_GetCellSafe(x, y) == CELL_EMPTY){
				NeighbourInfo info = MapGenerator_GetCellNeighbourInfo(x, y);

				if(info.count == 1 && MapGenerator_GetDistanceToCellType(x, y, CELL_TORCH) > minSpacing){
					Map_SetCell(x, y, CELL_TORCH);
					toSpawn--;
					attempts = 255;
				}
			}

			attempts--;
			Sounds_PumpStream();
		}
	}

	// Add monsters
	{
		uint8_t attempts = 255;
		uint8_t monstersToSpawn = (uint8_t)(8 + Game_floor);
		CellType monsterType = CELL_MONSTER;
		uint8_t minSpacing = 3;

		while(attempts > 0 && monstersToSpawn > 0){
			uint8_t x = Game_GetRandom() % MAP_WIDTH;
			uint8_t y = Game_GetRandom() % MAP_HEIGHT;

			if(Map_GetCellSafe(x, y) == CELL_EMPTY && Map_IsClearLine(WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), WORLD_CELL_CENTER(playerStartX), WORLD_CELL_CENTER(playerStartY)) == false){
				NeighbourInfo info = MapGenerator_GetCellNeighbourInfo(x, y);
				if(info.count == 0 && MapGenerator_GetDistanceToCellType(x, y, monsterType) > minSpacing){
					Map_SetCell(x, y, monsterType);
					monstersToSpawn--;
					attempts = 255;
				}
			}

			attempts--;
			Sounds_PumpStream();
		}
	}

	// Add blocking decorations
	{
		uint8_t attempts = 255;
		uint8_t toSpawn = 255;
		CellType cellType = CELL_URN;
		uint8_t minSpacing = 3;

		while(attempts > 0 && toSpawn > 0){
			uint8_t x = Game_GetRandom() % MAP_WIDTH;
			uint8_t y = Game_GetRandom() % MAP_HEIGHT;

			if(Map_GetCellSafe(x, y) == CELL_EMPTY){
				NeighbourInfo info = MapGenerator_GetCellNeighbourInfo(x, y);

				if(NeighbourInfo_IsCorner(&info) && MapGenerator_GetDistanceToCellType(x, y, cellType) > minSpacing){
					Map_SetCell(x, y, cellType);
					toSpawn--;
					attempts = 255;
				}
			}

			attempts--;
			Sounds_PumpStream();
		}
	}

	// Add entrance and exit
	Map_SetCell(1, 1, CELL_ENTRANCE);
	Map_SetCell(MAP_WIDTH - 3, MAP_HEIGHT - 3, CELL_EXIT);

	// Add sign
	if(false){
		uint16_t attempts = 65535;
		const uint8_t closeness = 5;

		while(attempts > 0){
			uint8_t x = Game_GetRandom() % closeness;
			uint8_t y = Game_GetRandom() % closeness;

			if(Map_GetCellSafe(x, y) == CELL_EMPTY
				&&	Map_GetCellSafe(x - 1, y) == CELL_EMPTY
				&&	Map_GetCellSafe(x, y - 1) == CELL_EMPTY
				&&	Map_GetCellSafe(x + 1, y) == CELL_EMPTY
				&&	Map_GetCellSafe(x, y + 1) == CELL_EMPTY
				&&	Map_GetCellSafe(x - 1, y - 1) == CELL_EMPTY
				&&	Map_GetCellSafe(x + 1, y - 1) == CELL_EMPTY
				&&	Map_GetCellSafe(x - 1, y + 1) == CELL_EMPTY
				&&	Map_GetCellSafe(x + 1, y + 1) == CELL_EMPTY
				&& Map_IsClearLine(WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y), WORLD_CELL_CENTER(playerStartX), WORLD_CELL_CENTER(playerStartY)))
			{
				Map_SetCell(x, y, CELL_SIGN);
				break;
			}

			attempts--;
		}
	}else if(Game_floor == 1){
		Map_SetCell(2, 2, CELL_SIGN);
	}
	
	// Add treasure / items
	{
		uint16_t attempts = 65535;
		uint8_t toSpawn = 8;
		CellType cellType = CELL_CHEST;
		uint8_t minSpacing = 3;
		uint8_t minExitSpacing = 6;

		while(attempts > 0 && toSpawn > 0){
			uint8_t x = Game_GetRandom() % MAP_WIDTH;
			uint8_t y = Game_GetRandom() % MAP_HEIGHT;

			switch(Game_GetRandom() % 5){
			case 0:
				cellType = CELL_POTION;
				break;
			case 1:
				cellType = CELL_COINS;
				break;
			case 2:
				cellType = CELL_CHEST;
				break;
			case 3:
				cellType = CELL_CROWN;
				break;
			case 4:
				cellType = CELL_SCROLL;
				break;
			}

			if(Map_GetCellSafe(x, y) == CELL_EMPTY){
				NeighbourInfo info = MapGenerator_GetCellNeighbourInfo(x, y);

				if(info.count == 1 
				&& MapGenerator_GetDistanceToCellType(x, y, cellType) > minSpacing
				&& MapGenerator_GetDistanceToCellType(x, y, CELL_ENTRANCE) > minExitSpacing
				&& MapGenerator_GetDistanceToCellType(x, y, CELL_EXIT) > minExitSpacing){
					Map_SetCell(x, y, cellType);
					toSpawn--;
					attempts = 255;
				}
			}

			attempts--;
			Sounds_PumpStream();
		}
	}
}
