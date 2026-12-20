#include "Engine.h"
#include "World.h"
#include "WolfSpi.h"
#include "TileTypes.h"
#include "Sounds.h"
#include "WorldFrameCache.h"

#if !defined(WOLF3D_REFERENCE_WORLD_CACHE)
static WorldFrameCache World_frameCache;
#endif

static void World_invalidateFrameLists(uint8_t lists)
{
#if !defined(WOLF3D_REFERENCE_WORLD_CACHE)
    World_frameCache.flags |= lists;
#else
    (void)lists;
#endif
}

static uint16_t World_actorAddr(uint8_t id)
{
	return (uint16_t)(WOLF_SPI_WORLD_ACTOR_ADDR + ((uint16_t)id * sizeof(Actor)));
}

static uint16_t World_itemAddr(uint8_t id)
{
	return (uint16_t)(WOLF_SPI_WORLD_ITEM_ADDR + ((uint16_t)id * sizeof(Item)));
}

static uint16_t World_doorAddr(uint8_t id)
{
	return (uint16_t)(WOLF_SPI_WORLD_DOOR_ADDR + ((uint16_t)id * sizeof(Door)));
}

static uint16_t World_cellOffset(int8_t x, int8_t z)
{
	return (uint16_t)(((uint16_t)(uint8_t)z * MAP_SIZE) + (uint8_t)x);
}

static bool World_validCell(int8_t x, int8_t z)
{
	return x >= 0 && z >= 0 && x < MAP_SIZE && z < MAP_SIZE;
}

static uint8_t World_readCellMap(uint16_t baseAddr, int8_t x, int8_t z)
{
	uint8_t id = WORLD_NONE_ID;

	if(!World_validCell(x, z))
	{
		return WORLD_NONE_ID;
	}

	WolfSpi_readEx(WOLF_SPI_USER_SECTION_WORLD_CELL_READ, WOLF_SPI_BANK_LEVEL, (uint16_t)(baseAddr + World_cellOffset(x, z)), &id, 1);
	return id;
}

static uint16_t World_rowFlagsAddr(uint16_t cellMapAddr)
{
    return WOLF_SPI_WORLD_ROWS_ADDR + ((cellMapAddr-WOLF_SPI_WORLD_ACTOR_CELL_ADDR) >> 6);
}

static void World_writeCellMap(uint16_t baseAddr, int8_t x, int8_t z, uint8_t id)
{
	if(!World_validCell(x, z))
	{
		return;
	}

	World_invalidateFrameLists(baseAddr == WOLF_SPI_WORLD_ACTOR_CELL_ADDR ? WORLD_LIST_ACTORS :
        baseAddr == WOLF_SPI_WORLD_ITEM_CELL_ADDR ? WORLD_LIST_ITEMS :
        baseAddr == WOLF_SPI_WORLD_DOOR_CELL_ADDR ? WORLD_LIST_DOORS : WORLD_LIST_ALL);
	WolfSpi_writeEx(WOLF_SPI_USER_SECTION_WORLD_CELL_WRITE, WOLF_SPI_BANK_LEVEL, (uint16_t)(baseAddr + World_cellOffset(x, z)), &id, 1);
    if(id != WORLD_NONE_ID)
    {
        /* Never clear on removal: stale occupied rows only cost a scan.
         * Mark before the next frame-list build can visit a new actor row. */
        uint8_t present = 1;
        WolfSpi_writeEx(WOLF_SPI_USER_SECTION_WORLD_CELL_WRITE, WOLF_SPI_BANK_LEVEL,
            World_rowFlagsAddr(baseAddr)+z, &present, 1);
    }
}


static void World_addUniqueSorted(uint8_t* ids, uint8_t* count, uint8_t maxCount, uint8_t id)
{
	uint8_t insert;
	uint8_t shiftEnd;

	if(id == WORLD_NONE_ID || maxCount == 0)
	{
		return;
	}

	/* Keep a canonical sorted list of the lowest maxCount IDs.
	 * This matters for lockstep/network determinism: if P1 and P2 scan
	 * different map regions and the list overflows, the result must not depend
	 * on which player region was scanned first. */
	for(insert = 0; insert < *count; insert++)
	{
		if(ids[insert] == id)
		{
			return;
		}
		if(ids[insert] > id)
		{
			break;
		}
	}

	if(*count >= maxCount)
	{
		/* Full list and this ID sorts after all kept IDs: ignore it.
		 * If it sorts before the current tail, insert and drop the tail. */
		if(insert >= maxCount)
		{
			return;
		}
		shiftEnd = (uint8_t)(maxCount - 1);
	}
	else
	{
		shiftEnd = *count;
		(*count)++;
	}

	for(uint8_t n = shiftEnd; n > insert; n--)
	{
		ids[n] = ids[n - 1];
	}

	ids[insert] = id;
}

static void World_addMovingDoor(World* self, uint8_t id)
{
	World_addUniqueSorted(self->movingDoorIds, &self->movingDoorCount, WORLD_ACTIVE_DOORS, id);
    World_invalidateFrameLists(WORLD_LIST_DOORS);
}

static void World_scanSquareToList(uint16_t cellMapAddr, int8_t centerX, int8_t centerZ, uint8_t radius, uint8_t* ids, uint8_t* count, uint8_t maxCount, bool buildActive)
{
	uint8_t row[(WORLD_RENDER_RADIUS * 2) + 1];
	int8_t startX = centerX - (int8_t)radius;
	int8_t endX = centerX + (int8_t)radius;
	int8_t startZ = centerZ - (int8_t)radius;
	int8_t endZ = centerZ + (int8_t)radius;

	if(startX < 0)
	{
		startX = 0;
	}
	if(startZ < 0)
	{
		startZ = 0;
	}
	if(endX >= MAP_SIZE)
	{
		endX = MAP_SIZE - 1;
	}
	if(endZ >= MAP_SIZE)
	{
		endZ = MAP_SIZE - 1;
	}

    uint8_t rows[WORLD_RENDER_RADIUS*2+1];
    WolfSpi_readEx(WOLF_SPI_USER_SECTION_WORLD_SCAN, WOLF_SPI_BANK_LEVEL,
        World_rowFlagsAddr(cellMapAddr)+startZ, rows, endZ-startZ+1);
	for(int8_t z = startZ; z <= endZ; z++)
	{
        if(!rows[(uint8_t)(z-startZ)]) continue;
		uint8_t len = (uint8_t)(endX - startX + 1);
		WolfSpi_readEx(WOLF_SPI_USER_SECTION_WORLD_SCAN, WOLF_SPI_BANK_LEVEL, (uint16_t)(cellMapAddr + World_cellOffset(startX, z)), row, len);
        bool activeRow = buildActive && (uint8_t)(z-centerZ+WORLD_ACTIVE_RADIUS) <= WORLD_ACTIVE_RADIUS*2;
        for(uint8_t n=0; n<len; ++n)
        {
            uint8_t id = row[n];
            if(id == WORLD_NONE_ID) continue;
            World_addUniqueSorted(ids, count, maxCount, id);
            /* Visit each cell once. Only occupied cells need the inner-radius
             * test; build that list independently of render-list overflow. */
            if(activeRow && (uint8_t)(startX+n-centerX+WORLD_ACTIVE_RADIUS) <= WORLD_ACTIVE_RADIUS*2)
                World_addUniqueSorted(engine.world.activeActorIds, &engine.world.activeActorCount,
                    WORLD_ACTIVE_ACTORS, id);
        }
	}
}

static bool World_spawnActorForDifficulty(uint8_t tile, uint8_t* actorType)
{
	switch(tile)
	{
	case Tile_Actor_Guard_Easy:
		*actorType = ActorType_Guard;
		return true;
	case Tile_Actor_Guard_Medium:
		*actorType = ActorType_Guard;
		return engine.difficulty >= Difficulty_Medium;
	case Tile_Actor_Guard_Hard:
		*actorType = ActorType_Guard;
		return engine.difficulty >= Difficulty_Hard;
	case Tile_Actor_SS_Easy:
		*actorType = ActorType_SS;
		return true;
	case Tile_Actor_SS_Medium:
		*actorType = ActorType_SS;
		return engine.difficulty >= Difficulty_Medium;
	case Tile_Actor_SS_Hard:
		*actorType = ActorType_SS;
		return engine.difficulty >= Difficulty_Hard;
	case Tile_Actor_Officer_Easy:
#if WOLF3D_ENABLE_OFFICER
		*actorType = ActorType_Officer;
		return true;
#else
		return false;
#endif
	case Tile_Actor_Officer_Medium:
#if WOLF3D_ENABLE_OFFICER
		*actorType = ActorType_Officer;
		return engine.difficulty >= Difficulty_Medium;
#else
		return false;
#endif
	case Tile_Actor_Officer_Hard:
#if WOLF3D_ENABLE_OFFICER
		*actorType = ActorType_Officer;
		return engine.difficulty >= Difficulty_Hard;
#else
		return false;
#endif
	case Tile_Actor_Mutant_Easy:
#if WOLF3D_ENABLE_MUTANT
		*actorType = ActorType_Mutant;
		return true;
#else
		return false;
#endif
	case Tile_Actor_Mutant_Medium:
#if WOLF3D_ENABLE_MUTANT
		*actorType = ActorType_Mutant;
		return engine.difficulty >= Difficulty_Medium;
#else
		return false;
#endif
	case Tile_Actor_Mutant_Hard:
#if WOLF3D_ENABLE_MUTANT
		*actorType = ActorType_Mutant;
		return engine.difficulty >= Difficulty_Hard;
#else
		return false;
#endif
	case Tile_Actor_Dog_Easy:
		*actorType = ActorType_Dog;
		return true;
	case Tile_Actor_Dog_Medium:
		*actorType = ActorType_Dog;
		return engine.difficulty >= Difficulty_Medium;
	case Tile_Actor_Dog_Hard:
		*actorType = ActorType_Dog;
		return engine.difficulty >= Difficulty_Hard;
	case Tile_Actor_Boss:
#if WOLF3D_ENABLE_BOSS
		*actorType = ActorType_Boss;
		return true;
#else
		return false;
#endif
	case Tile_Actor_FakeHitler:
#if WOLF3D_ENABLE_REGISTERED_BOSSES
		*actorType = ActorType_FakeHitler;
		return true;
#else
		return false;
#endif
	default:
		break;
	}

	return false;
}

static uint8_t World_allocActorId(uint8_t preferredId)
{
	Actor actor;

	if(preferredId < WORLD_MAX_ACTORS)
	{
		World_readActor(preferredId, &actor);
		if(actor.type == ActorType_Empty)
		{
			return preferredId;
		}
	}

	for(uint8_t id = 0; id < WORLD_MAX_ACTORS; id++)
	{
		World_readActor(id, &actor);
		if(actor.type == ActorType_Empty)
		{
			return id;
		}
	}

	return WORLD_NONE_ID;
}

static uint8_t World_allocItemId(World* self, uint8_t preferredId)
{
	Item item;

	if(preferredId < WORLD_MAX_ITEMS)
	{
		World_readItem(preferredId, &item);
		if(item.type == 0)
		{
			return preferredId;
		}
	}

	for(uint8_t tries = 0; tries < WORLD_MAX_ITEMS; tries++)
	{
		uint8_t id = self->dynamicItemCursor;
		self->dynamicItemCursor++;
		if(self->dynamicItemCursor >= WORLD_MAX_ITEMS)
		{
			self->dynamicItemCursor = 0;
		}

		World_readItem(id, &item);
		if(item.type == 0)
		{
			return id;
		}
	}

	return WORLD_NONE_ID;
}

static uint8_t World_allocDoorId(void)
{
	Door door;

	for(uint8_t id = 0; id < WORLD_MAX_DOORS; id++)
	{
		World_readDoor(id, &door);
		if(door.type == DoorType_None)
		{
			return id;
		}
	}

	return WORLD_NONE_ID;
}

void World_init(World* self)
{
	memset(self, 0, sizeof(*self));
	self->dynamicItemCursor = 0;
    World_invalidateFrameLists(WORLD_LIST_ALL);
}

void World_initLevel(World* self, Map* map)
{
	Actor emptyActor;
	Item emptyItem;
	Door emptyDoor;
	uint8_t pair[2];

	World_init(self);
	memset(&emptyActor, 0, sizeof(emptyActor));
	memset(&emptyItem, 0, sizeof(emptyItem));
	memset(&emptyDoor, 0, sizeof(emptyDoor));

	for(uint8_t n = 0; n < WORLD_MAX_ACTORS; n++)
	{
		World_writeActor(n, &emptyActor);
	}
	for(uint8_t n = 0; n < WORLD_MAX_ITEMS; n++)
	{
		World_writeItem(n, &emptyItem);
	}
	for(uint8_t n = 0; n < WORLD_MAX_DOORS; n++)
	{
		World_writeDoor(n, &emptyDoor);
	}

	WolfSpi_fillEx(WOLF_SPI_USER_SECTION_WORLD_ACTOR_CLEAR, WOLF_SPI_BANK_LEVEL, WOLF_SPI_WORLD_ACTOR_CELL_ADDR, WORLD_NONE_ID, MAP_SIZE * MAP_SIZE);
	WolfSpi_fillEx(WOLF_SPI_USER_SECTION_WORLD_ITEM_CLEAR, WOLF_SPI_BANK_LEVEL, WOLF_SPI_WORLD_ITEM_CELL_ADDR, WORLD_NONE_ID, MAP_SIZE * MAP_SIZE);
	WolfSpi_fillEx(WOLF_SPI_USER_SECTION_WORLD_DOOR_CLEAR, WOLF_SPI_BANK_LEVEL, WOLF_SPI_WORLD_DOOR_CELL_ADDR, WORLD_NONE_ID, MAP_SIZE * MAP_SIZE);
    WolfSpi_fillEx(WOLF_SPI_USER_SECTION_WORLD_ACTOR_CLEAR, WOLF_SPI_BANK_LEVEL,
        WOLF_SPI_WORLD_ROWS_ADDR, 0, MAP_SIZE*3);
	map->enemyCount = 0;
	map->secretCount = 0;
	map->treasureCount = 0;

	for(int8_t z = 0; z < MAP_SIZE; z++)
	{
		for(int8_t x = 0; x < MAP_SIZE; x++)
		{
			Map_streamData(map, pair, MapRead_Horizontal, x, z, 1);
			uint8_t tile = pair[0];
			uint8_t metadata = pair[1];

			if(tile >= Tile_FirstActor && tile <= Tile_LastActor)
			{
				uint8_t actorType = ActorType_Empty;
				if(World_spawnActorForDifficulty(tile, &actorType))
				{
					uint8_t id = World_allocActorId(metadata);
					if(id != WORLD_NONE_ID)
					{
						Actor actor;
						Actor_init(&actor, id, actorType, x, z);
						World_writeActor(id, &actor);
						World_writeCellMap(WOLF_SPI_WORLD_ACTOR_CELL_ADDR, x, z, id);
						if(map->enemyCount < 255)
						{
							map->enemyCount++;
						}
					}
				}
			}
			else if(tile >= Tile_FirstItem && tile <= Tile_LastItem)
			{
				World_createItem(tile, x, z, metadata);
				if(tile == Tile_Item_Cross || tile == Tile_Item_Chalice || tile == Tile_Item_Bible || tile == Tile_Item_Crown || tile == Tile_Item_1UP)
				{
					if(map->treasureCount < 255)
					{
						map->treasureCount++;
					}
				}
			}
			else if(tile >= Tile_FirstDoor && tile <= Tile_LastDoor)
			{
				uint8_t textureId = 18;
				if(tile == Tile_Door_Elevator_Horizontal || tile == Tile_Door_Elevator_Vertical)
				{
					textureId = 12;
				}
				World_createDoor((uint8_t)(tile - Tile_FirstDoor + 1), textureId, x, z);
			}
			else if(tile == Tile_SecretPushWall)
			{
				World_createDoor(DoorType_SecretPushWall, metadata, x, z);
				if(map->secretCount < 255)
				{
					map->secretCount++;
				}
			}
		}
	}
}

void World_readActor(uint8_t id, Actor* actor)
{
	if(id >= WORLD_MAX_ACTORS)
	{
		memset(actor, 0, sizeof(*actor));
		return;
	}
	WolfSpi_readEx(WOLF_SPI_USER_SECTION_WORLD_ACTOR_READ, WOLF_SPI_BANK_LEVEL, World_actorAddr(id), actor, sizeof(*actor));
}

void World_writeActor(uint8_t id, const Actor* actor)
{
	if(id >= WORLD_MAX_ACTORS)
	{
		return;
	}
	WolfSpi_writeEx(WOLF_SPI_USER_SECTION_WORLD_ACTOR_WRITE, WOLF_SPI_BANK_LEVEL, World_actorAddr(id), actor, sizeof(*actor));
}

bool World_actorExists(uint8_t id)
{
	Actor actor;
	World_readActor(id, &actor);
	return actor.type != ActorType_Empty;
}

void World_readItem(uint8_t id, Item* item)
{
	if(id >= WORLD_MAX_ITEMS)
	{
		memset(item, 0, sizeof(*item));
		return;
	}
	WolfSpi_readEx(WOLF_SPI_USER_SECTION_WORLD_ITEM_READ, WOLF_SPI_BANK_LEVEL, World_itemAddr(id), item, sizeof(*item));
}

void World_writeItem(uint8_t id, const Item* item)
{
	if(id >= WORLD_MAX_ITEMS)
	{
		return;
	}
	WolfSpi_writeEx(WOLF_SPI_USER_SECTION_WORLD_ITEM_WRITE, WOLF_SPI_BANK_LEVEL, World_itemAddr(id), item, sizeof(*item));
}

void World_readDoor(uint8_t id, Door* door)
{
	if(id >= WORLD_MAX_DOORS)
	{
		memset(door, 0, sizeof(*door));
		return;
	}
	WolfSpi_readEx(WOLF_SPI_USER_SECTION_WORLD_DOOR_READ, WOLF_SPI_BANK_LEVEL, World_doorAddr(id), door, sizeof(*door));
}

void World_writeDoor(uint8_t id, const Door* door)
{
	if(id >= WORLD_MAX_DOORS)
	{
		return;
	}
	WolfSpi_writeEx(WOLF_SPI_USER_SECTION_WORLD_DOOR_WRITE, WOLF_SPI_BANK_LEVEL, World_doorAddr(id), door, sizeof(*door));
}

uint8_t World_getActorIdAt(int8_t x, int8_t z)
{
	return World_readCellMap(WOLF_SPI_WORLD_ACTOR_CELL_ADDR, x, z);
}

void World_getActorIdsAround(int8_t cellX, int8_t cellZ, uint8_t* ids, uint8_t* count, uint8_t maxCount)
{
	int8_t startX = (int8_t)(cellX - 1);
	int8_t endX = (int8_t)(cellX + 1);
	int8_t startZ = (int8_t)(cellZ - 1);
	int8_t endZ = (int8_t)(cellZ + 1);
	uint8_t row[3];

	*count = 0;

	if(startX < 0)
	{
		startX = 0;
	}
	if(startZ < 0)
	{
		startZ = 0;
	}
	if(endX >= MAP_SIZE)
	{
		endX = MAP_SIZE - 1;
	}
	if(endZ >= MAP_SIZE)
	{
		endZ = MAP_SIZE - 1;
	}

	for(int8_t z = startZ; z <= endZ; z++)
	{
		uint8_t len = (uint8_t)(endX - startX + 1);
		WolfSpi_readEx(WOLF_SPI_USER_SECTION_WORLD_ACTOR_SCAN, WOLF_SPI_BANK_LEVEL, (uint16_t)(WOLF_SPI_WORLD_ACTOR_CELL_ADDR + World_cellOffset(startX, z)), row, len);
		for(uint8_t n = 0; n < len; n++)
		{
			World_addUniqueSorted(ids, count, maxCount, row[n]);
		}
	}
}

uint8_t World_getItemIdAt(int8_t x, int8_t z)
{
	return World_readCellMap(WOLF_SPI_WORLD_ITEM_CELL_ADDR, x, z);
}

uint8_t World_getDoorIdAt(int8_t x, int8_t z)
{
	return World_readCellMap(WOLF_SPI_WORLD_DOOR_CELL_ADDR, x, z);
}

bool World_createItem(uint8_t type, int8_t x, int8_t z, uint8_t spawnId)
{
	Item item;
	uint8_t id;

	if(!World_validCell(x, z))
	{
		return false;
	}

	if(World_getItemIdAt(x, z) != WORLD_NONE_ID)
	{
		return false;
	}

	id = World_allocItemId(&engine.world, spawnId == DYNAMIC_ITEM_ID ? WORLD_NONE_ID : spawnId);
	if(id == WORLD_NONE_ID)
	{
		return false;
	}

	item.type = type;
	item.spawnId = spawnId;
	item.x = x;
	item.z = z;
	World_writeItem(id, &item);
	World_writeCellMap(WOLF_SPI_WORLD_ITEM_CELL_ADDR, x, z, id);
	return true;
}

void World_removeItem(uint8_t id)
{
	Item item;

	World_readItem(id, &item);
	if(item.type == 0)
	{
		return;
	}

	World_writeCellMap(WOLF_SPI_WORLD_ITEM_CELL_ADDR, item.x, item.z, WORLD_NONE_ID);
	item.type = 0;
	World_writeItem(id, &item);
}

bool World_createDoor(uint8_t type, uint8_t texture, int8_t x, int8_t z)
{
	Door door;
	uint8_t id;

	if(!World_validCell(x, z))
	{
		return false;
	}

	if(World_getDoorIdAt(x, z) != WORLD_NONE_ID)
	{
		return false;
	}

	id = World_allocDoorId();
	if(id == WORLD_NONE_ID)
	{
		return false;
	}

	door.x = x;
	door.z = z;
	door.originX = x;
	door.originZ = z;
	door.open = 0;
	door.state = DoorState_Idle;
	door.type = type;
	door.texture = texture;

	World_writeDoor(id, &door);
	World_writeCellMap(WOLF_SPI_WORLD_DOOR_CELL_ADDR, x, z, id);
	return true;
}

bool World_getDoorAt(int8_t x, int8_t z, Door* outDoor)
{
	uint8_t id = World_getDoorIdAt(x, z);
	if(id == WORLD_NONE_ID)
	{
		return false;
	}
	World_readDoor(id, outDoor);
	return outDoor->type != DoorType_None;
}

bool World_tryMoveActorTarget(uint8_t actorId, Actor* actor, int8_t newX, int8_t newZ)
{
	uint8_t occupant;
	Actor other;

	if(!World_validCell(newX, newZ))
	{
		return false;
	}

	occupant = World_readCellMap(WOLF_SPI_WORLD_ACTOR_CELL_ADDR, newX, newZ);
	if(occupant != WORLD_NONE_ID && occupant != actorId)
	{
		World_readActor(occupant, &other);
		if(other.type != ActorType_Empty && other.hp > 0)
		{
			return false;
		}
	}

	World_writeCellMap(WOLF_SPI_WORLD_ACTOR_CELL_ADDR, actor->targetCellX, actor->targetCellZ, WORLD_NONE_ID);
	World_writeCellMap(WOLF_SPI_WORLD_ACTOR_CELL_ADDR, newX, newZ, actorId);
	actor->targetCellX = (uint8_t)newX;
	actor->targetCellZ = (uint8_t)newZ;
	return true;
}

static bool World_cellNearPlayer(int8_t cellX, int8_t cellZ, const Player* player, uint8_t radius)
{
	int8_t playerCellX = WORLD_TO_CELL(player->x);
	int8_t playerCellZ = WORLD_TO_CELL(player->z);
	int8_t dx = cellX - playerCellX;
	int8_t dz = cellZ - playerCellZ;

	return dx >= -(int8_t)radius && dx <= (int8_t)radius && dz >= -(int8_t)radius && dz <= (int8_t)radius;
}

bool World_isActorIdActive(World* self, uint8_t id)
{
	for(uint8_t n = 0; n < self->activeActorCount; n++)
	{
		if(self->activeActorIds[n] == id)
		{
			return true;
		}
	}
	return false;
}

void World_buildFrameLists(World* self)
{
	int8_t playerCellX = WORLD_TO_CELL(engine.player.x);
	int8_t playerCellZ = WORLD_TO_CELL(engine.player.z);
    bool remote = engine.playerCount > 1 && engine.remotePlayerActive;
    int8_t p2CellX = remote ? WORLD_TO_CELL(engine.remotePlayer.x) : 0;
    int8_t p2CellZ = remote ? WORLD_TO_CELL(engine.remotePlayer.z) : 0;
#if defined(WOLF3D_REFERENCE_WORLD_CACHE)
    uint8_t dirty = WORLD_LIST_ALL;
#else
    uint8_t flags = World_frameCache.flags;
    uint8_t dirty = flags & WORLD_LIST_ALL;
    if(!(flags & WORLD_LIST_VALID) || playerCellX != World_frameCache.playerX || playerCellZ != World_frameCache.playerZ)
        dirty = WORLD_LIST_ALL;
    else if(!!(flags & WORLD_LIST_REMOTE) != remote ||
            (remote && (p2CellX != World_frameCache.remoteX || p2CellZ != World_frameCache.remoteZ)))
        dirty |= WORLD_LIST_ACTORS;
#endif

	/* Scan P1's actor map once. Equal radii can share the sorted list;
     * otherwise the row scanner independently builds the inner active list.
     * P2 then contributes its activation region in canonical ID order. */
    if(dirty & WORLD_LIST_ACTORS){
        self->activeActorCount = 0;
        self->renderActorCount = 0;
#if WORLD_RENDER_RADIUS == WORLD_ACTIVE_RADIUS
	World_scanSquareToList(WOLF_SPI_WORLD_ACTOR_CELL_ADDR, playerCellX, playerCellZ, WORLD_RENDER_RADIUS, self->renderActorIds, &self->renderActorCount, WORLD_ACTIVE_ACTORS, false);
	self->activeActorCount = self->renderActorCount;
	for(uint8_t n = 0; n < self->renderActorCount; n++)
	{
		self->activeActorIds[n] = self->renderActorIds[n];
	}
#else
	World_scanSquareToList(WOLF_SPI_WORLD_ACTOR_CELL_ADDR, playerCellX, playerCellZ, WORLD_RENDER_RADIUS, self->renderActorIds, &self->renderActorCount, WORLD_ACTIVE_ACTORS, true);
#endif
    }

	/* Items are only rendered from player 1's camera.  Player 2 pickup uses
	 * direct cell lookup, so scanning player 2's item region just burns SPI time. */
    if(dirty & WORLD_LIST_ITEMS){
        self->activeItemCount = 0;
	    World_scanSquareToList(WOLF_SPI_WORLD_ITEM_CELL_ADDR, playerCellX, playerCellZ, WORLD_RENDER_RADIUS, self->activeItemIds, &self->activeItemCount, WORLD_ACTIVE_ITEMS, false);
    }

	if((dirty & WORLD_LIST_ACTORS) && remote)
	{
		World_scanSquareToList(WOLF_SPI_WORLD_ACTOR_CELL_ADDR, p2CellX, p2CellZ, WORLD_ACTIVE_RADIUS, self->activeActorIds, &self->activeActorCount, WORLD_ACTIVE_ACTORS, false);
	}

    if(dirty & WORLD_LIST_DOORS){
        self->activeDoorCount = 0;
	World_scanSquareToList(WOLF_SPI_WORLD_DOOR_CELL_ADDR, playerCellX, playerCellZ, WORLD_RENDER_RADIUS, self->activeDoorIds, &self->activeDoorCount, WORLD_ACTIVE_DOORS, false);
	for(uint8_t n = 0; n < self->movingDoorCount; n++)
	{
		World_addUniqueSorted(self->activeDoorIds, &self->activeDoorCount, WORLD_ACTIVE_DOORS, self->movingDoorIds[n]);
	}
    }
#if !defined(WOLF3D_REFERENCE_WORLD_CACHE)
    World_frameCache.playerX = playerCellX;
    World_frameCache.playerZ = playerCellZ;
    World_frameCache.remoteX = p2CellX;
    World_frameCache.remoteZ = p2CellZ;
    World_frameCache.flags = WORLD_LIST_VALID | (remote ? WORLD_LIST_REMOTE : 0);
#endif
}

void World_updateActors(World* self)
{
	for(uint8_t n = 0; n < self->activeActorCount; n++)
	{
		uint8_t id = self->activeActorIds[n];
		Actor actor;

		World_readActor(id, &actor);
		if(actor.type == ActorType_Empty)
		{
			continue;
		}

		Actor_update(&actor);
		World_writeActor(id, &actor);
	}
}

void World_damageActorById(uint8_t id, int amount)
{
	Actor actor;

	World_readActor(id, &actor);
	if(actor.type == ActorType_Empty)
	{
		return;
	}

	Actor_damage(&actor, amount);
	World_writeActor(id, &actor);
}

void World_updateDoors(World* self)
{
	uint8_t keptCount = 0;

	for(uint8_t n = 0; n < self->movingDoorCount; n++)
	{
		uint8_t id = self->movingDoorIds[n];
		Door door;
		int8_t oldX;
		int8_t oldZ;

		World_readDoor(id, &door);
		if(door.type == DoorType_None || door.state == DoorState_Idle)
		{
			continue;
		}

		oldX = door.x;
		oldZ = door.z;
		Door_update(&door);

		if(oldX != door.x || oldZ != door.z)
		{
			World_writeCellMap(WOLF_SPI_WORLD_DOOR_CELL_ADDR, oldX, oldZ, WORLD_NONE_ID);
			World_writeCellMap(WOLF_SPI_WORLD_DOOR_CELL_ADDR, door.x, door.z, id);
		}

		World_writeDoor(id, &door);

		if(door.state != DoorState_Idle)
		{
			self->movingDoorIds[keptCount++] = id;
		}
	}

    if(self->movingDoorCount != keptCount){
        World_invalidateFrameLists(WORLD_LIST_DOORS);
    }
	self->movingDoorCount = keptCount;
}

bool World_openDoorAtForPlayer(int8_t x, int8_t z, int8_t direction, const Player* player)
{
	uint8_t id;
	Door door;

	id = World_getDoorIdAt(x, z);
	if(id == WORLD_NONE_ID)
	{
		return false;
	}

	World_readDoor(id, &door);
	if(door.type == DoorType_None)
	{
		return false;
	}

	if(door.type == DoorType_SecretPushWall)
	{
		if(direction != Direction_None && door.state == DoorState_Idle && door.open == 0)
		{
			int8_t offX = pgm_read_byte(&PushWallDirections[(direction) * 2]);
			int8_t offZ = pgm_read_byte(&PushWallDirections[(direction) * 2 + 1]);

			if(Map_isValid(&engine.map, x + offX, z + offZ) && !Map_isBlocked(&engine.map, x + offX, z + offZ))
			{
				Platform_playSoundCell(Sound_PushWall, x, z);
				if(player->secretsFound < 255)
				{
					((Player*)player)->secretsFound++;
				}
				door.state = DoorState_FirstPushWallState + direction;
				World_writeDoor(id, &door);
				World_addMovingDoor(&engine.world, id);
				return true;
			}
		}
	}
	else
	{
		if((door.type == DoorType_Locked1Horizontal || door.type == DoorType_Locked1Vertical) && !player->inventory.hasKey1)
		{
			return false;
		}

		if((door.type == DoorType_Locked2Horizontal || door.type == DoorType_Locked2Vertical) && !player->inventory.hasKey2)
		{
			return false;
		}

		if(door.state != DoorState_Opening && door.open == 0)
		{
			Platform_playSoundCell(Sound_OpenDoor, x, z);
		}
		door.state = DoorState_Opening;
		World_writeDoor(id, &door);
		World_addMovingDoor(&engine.world, id);
		return true;
	}

	return false;
}


bool World_openDoorAt(int8_t x, int8_t z, int8_t direction)
{
	return World_openDoorAtForPlayer(x, z, direction, Engine_playerForNetworkSlot(0));
}
