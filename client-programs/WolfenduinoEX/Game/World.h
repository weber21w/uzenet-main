#ifndef WORLD_H_
#define WORLD_H_

#include "Defines.h"
#include "Actor.h"
#include "Map.h"
#include "Player.h"

#define WORLD_NONE_ID			0xff

#ifndef WORLD_MAX_ACTORS
#define WORLD_MAX_ACTORS		192
#endif
#ifndef WORLD_MAX_ITEMS
#define WORLD_MAX_ITEMS			224
#endif
#ifndef WORLD_MAX_DOORS
#define WORLD_MAX_DOORS			64
#endif

#define WORLD_ACTIVE_RADIUS		10
#define WORLD_RENDER_RADIUS		14

#define WORLD_ACTIVE_ACTORS		32
#define WORLD_ACTIVE_ITEMS		32
#define WORLD_ACTIVE_DOORS		32

#define WORLD_ACTOR_STICKY_FRAMES	120

typedef struct World
{
	uint8_t activeActorIds[WORLD_ACTIVE_ACTORS];
	uint8_t activeActorCount;

	uint8_t renderActorIds[WORLD_ACTIVE_ACTORS];
	uint8_t renderActorCount;

	uint8_t activeItemIds[WORLD_ACTIVE_ITEMS];
	uint8_t activeItemCount;

	uint8_t activeDoorIds[WORLD_ACTIVE_DOORS];
	uint8_t activeDoorCount;

	uint8_t movingDoorIds[WORLD_ACTIVE_DOORS];
	uint8_t movingDoorCount;

	uint8_t dynamicItemCursor;
} World;

void World_init(World* self);
void World_initLevel(World* self, Map* map);
void World_buildFrameLists(World* self);

void World_readActor(uint8_t id, Actor* actor);
void World_writeActor(uint8_t id, const Actor* actor);
bool World_actorExists(uint8_t id);
bool World_tryMoveActorTarget(uint8_t actorId, Actor* actor, int8_t newX, int8_t newZ);
void World_updateActors(World* self);
void World_damageActorById(uint8_t id, int amount);
bool World_isActorIdActive(World* self, uint8_t id);

void World_readItem(uint8_t id, Item* item);
void World_writeItem(uint8_t id, const Item* item);
uint8_t World_getActorIdAt(int8_t x, int8_t z);
void World_getActorIdsAround(int8_t cellX, int8_t cellZ, uint8_t* ids, uint8_t* count, uint8_t maxCount);
uint8_t World_getItemIdAt(int8_t x, int8_t z);
bool World_createItem(uint8_t type, int8_t x, int8_t z, uint8_t spawnId);
void World_removeItem(uint8_t id);

void World_readDoor(uint8_t id, Door* door);
void World_writeDoor(uint8_t id, const Door* door);
uint8_t World_getDoorIdAt(int8_t x, int8_t z);
bool World_createDoor(uint8_t type, uint8_t texture, int8_t x, int8_t z);
void World_updateDoors(World* self);
bool World_openDoorAt(int8_t x, int8_t z, int8_t direction);
bool World_openDoorAtForPlayer(int8_t x, int8_t z, int8_t direction, const Player* player);
bool World_getDoorAt(int8_t x, int8_t z, Door* outDoor);

#endif
