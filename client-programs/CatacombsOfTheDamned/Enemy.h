#ifndef ENEMY_H
#define ENEMY_H

#include "Defines.h"
#include "Entity.h"
#include "Draw.h"

typedef enum EnemyType{
	ENEMY_SKELETON,
	ENEMY_MAGE,
	ENEMY_BAT,
	ENEMY_SPIDER,
	ENEMY_NUM_TYPES,
	ENEMY_NONE = ENEMY_NUM_TYPES,
	ENEMY_PLAYER
}EnemyType;

typedef enum EnemyState{
	ENEMY_STATE_IDLE,
	ENEMY_STATE_MOVING,
	ENEMY_STATE_ATTACKING,
	ENEMY_STATE_STUNNED,
	ENEMY_STATE_DYING,
	ENEMY_STATE_DEAD
}EnemyState;

typedef struct EnemyArchetype{
	const uint16_t *spriteData;
	uint8_t hp;
	uint8_t movementSpeed;
	uint8_t attackStrength;
	uint8_t attackDuration;
	uint8_t stunDuration;
	uint8_t isRanged;
	uint8_t spriteScale;
	uint8_t spriteAnchor;
}EnemyArchetype;

typedef struct Enemy{
	Entity entity;
	uint8_t flags;
	uint8_t frameDelay;
	uint8_t hp;
	uint8_t targetCellX;
	uint8_t targetCellY;
}Enemy;

#ifndef ENEMY_MANAGER_MAX_ENEMIES
#define ENEMY_MANAGER_MAX_ENEMIES 19
#endif

extern Enemy EnemyManager_enemies[ENEMY_MANAGER_MAX_ENEMIES];

void Enemy_Init(Enemy *enemy, EnemyType type, int16_t x, int16_t y);
void Enemy_Tick(Enemy *enemy);
bool Enemy_IsValid(const Enemy *enemy);
bool Enemy_IsBoss(const Enemy *enemy);
void Enemy_Damage(Enemy *enemy, Entity *source, uint8_t amount);
void Enemy_Clear(Enemy *enemy);
const EnemyArchetype *Enemy_GetArchetype(const Enemy *enemy);
EnemyState Enemy_GetState(const Enemy *enemy);
EnemyType Enemy_GetType(const Enemy *enemy);

const uint16_t *EnemyArchetype_GetSpriteData(const EnemyArchetype *archetype);
uint8_t EnemyArchetype_GetHP(const EnemyArchetype *archetype);
uint8_t EnemyArchetype_GetMovementSpeed(const EnemyArchetype *archetype);
uint8_t EnemyArchetype_GetAttackStrength(const EnemyArchetype *archetype);
uint8_t EnemyArchetype_GetAttackDuration(const EnemyArchetype *archetype);
uint8_t EnemyArchetype_GetStunDuration(const EnemyArchetype *archetype);
bool EnemyArchetype_GetIsRanged(const EnemyArchetype *archetype);
uint8_t EnemyArchetype_GetSpriteScale(const EnemyArchetype *archetype);
AnchorType EnemyArchetype_GetSpriteAnchor(const EnemyArchetype *archetype);

void EnemyManager_Spawn(EnemyType enemyType, int16_t x, int16_t y);
void EnemyManager_SpawnBoss(void);
bool EnemyManager_HasBoss(void);
void EnemyManager_SpawnEnemies(void);
Enemy *EnemyManager_GetOverlappingEnemyEntity(const Entity *entity);
Enemy *EnemyManager_GetOverlappingEnemyPoint(int16_t x, int16_t y);
void EnemyManager_Init(void);
void EnemyManager_Draw(void);
void EnemyManager_Update(void);

#endif
