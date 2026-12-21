#include "Enemy.h"
#include "Defines.h"
#include "Draw.h"
#include "Map.h"
#include "FixedMath.h"
#include "Game.h"
#include "Projectile.h"
#include "Generated/SpriteTypes.h"
#include "Sounds.h"
#include "Screen.h"
#include "Particle.h"
#include "Pvs.h"

Enemy EnemyManager_enemies[ENEMY_MANAGER_MAX_ENEMIES];

static const EnemyArchetype Enemy_archetypes[ENEMY_NUM_TYPES] PROGMEM ={
	{ skeletonSpriteData, 50, 4, 20, 3, 2, false, 96, ANCHOR_FLOOR },
	{ mageSpriteData, 30, 5, 20, 3, 2, true, 96, ANCHOR_FLOOR },
	{ batSpriteData, 20, 7, 10, 2, 0, false, 80, ANCHOR_CENTER },
	{ spiderSpriteData, 10, 7, 5, 1, 0, false, 50, ANCHOR_FLOOR }
};

const uint16_t *EnemyArchetype_GetSpriteData(const EnemyArchetype *archetype){
	return (const uint16_t *)pgm_read_ptr(&archetype->spriteData);
}
uint8_t EnemyArchetype_GetHP(const EnemyArchetype *archetype) { return pgm_read_byte(&archetype->hp); }
uint8_t EnemyArchetype_GetMovementSpeed(const EnemyArchetype *archetype) { return pgm_read_byte(&archetype->movementSpeed); }
uint8_t EnemyArchetype_GetAttackStrength(const EnemyArchetype *archetype) { return pgm_read_byte(&archetype->attackStrength); }
uint8_t EnemyArchetype_GetAttackDuration(const EnemyArchetype *archetype) { return pgm_read_byte(&archetype->attackDuration); }
uint8_t EnemyArchetype_GetStunDuration(const EnemyArchetype *archetype) { return pgm_read_byte(&archetype->stunDuration); }
bool EnemyArchetype_GetIsRanged(const EnemyArchetype *archetype) { return pgm_read_byte(&archetype->isRanged) != 0; }
uint8_t EnemyArchetype_GetSpriteScale(const EnemyArchetype *archetype) { return pgm_read_byte(&archetype->spriteScale); }
AnchorType EnemyArchetype_GetSpriteAnchor(const EnemyArchetype *archetype) { return (AnchorType)pgm_read_byte(&archetype->spriteAnchor); }

static int16_t Clamp16(int16_t x, int16_t min, int16_t max){
	if(x < min)
		return min;
	if(x > max)
		return max;
	return x;
}

#define ENEMY_FLAGS_TYPE_MASK 0x07
#define ENEMY_FLAGS_STATE_MASK 0x38
#define ENEMY_FLAGS_STATE_SHIFT 3
#define ENEMY_FLAGS_TARGET_PLAYER 0x40
#define ENEMY_FLAGS_BOSS 0x80

static void Enemy_SetType(Enemy *enemy, EnemyType type){
	enemy->flags = (uint8_t)((enemy->flags & (uint8_t)~ENEMY_FLAGS_TYPE_MASK) | ((uint8_t)type & ENEMY_FLAGS_TYPE_MASK));
}

static void Enemy_SetState(Enemy *enemy, EnemyState state){
	enemy->flags = (uint8_t)((enemy->flags & (uint8_t)~ENEMY_FLAGS_STATE_MASK) | (((uint8_t)state << ENEMY_FLAGS_STATE_SHIFT) & ENEMY_FLAGS_STATE_MASK));
}

static uint8_t Enemy_GetTargetPlayer(const Enemy *enemy){
	return (enemy->flags & ENEMY_FLAGS_TARGET_PLAYER) ? 1 : 0;
}

static void Enemy_SetTargetPlayer(Enemy *enemy, uint8_t playerId){
	if(playerId & 1)
		enemy->flags |= ENEMY_FLAGS_TARGET_PLAYER;
	else
		enemy->flags &= (uint8_t)~ENEMY_FLAGS_TARGET_PLAYER;
}

bool Enemy_IsValid(const Enemy *enemy){
	return Enemy_GetType(enemy) != ENEMY_NONE;
}

bool Enemy_IsBoss(const Enemy *enemy){
	return (enemy->flags & ENEMY_FLAGS_BOSS) != 0;
}

void Enemy_Clear(Enemy *enemy){
	enemy->flags = ENEMY_NONE;
}

EnemyState Enemy_GetState(const Enemy *enemy){
	return (EnemyState)((enemy->flags & ENEMY_FLAGS_STATE_MASK) >> ENEMY_FLAGS_STATE_SHIFT);
}

EnemyType Enemy_GetType(const Enemy *enemy){
	return (EnemyType)(enemy->flags & ENEMY_FLAGS_TYPE_MASK);
}

const EnemyArchetype *Enemy_GetArchetype(const Enemy *enemy){
	EnemyType type = Enemy_GetType(enemy);
	if(type == ENEMY_NONE || type >= ENEMY_NUM_TYPES)
		return NULL;
	return &Enemy_archetypes[(uint8_t)type];
}

void Enemy_Init(Enemy *enemy, EnemyType initType, int16_t initX, int16_t initY){
	enemy->flags = 0;
	Enemy_SetState(enemy, ENEMY_STATE_IDLE);
	Enemy_SetType(enemy, initType);
	enemy->entity.x = initX;
	enemy->entity.y = initY;
	enemy->frameDelay = 0;
	enemy->targetCellX = CELL_FROM_WORLD(enemy->entity.x);
	enemy->targetCellY = CELL_FROM_WORLD(enemy->entity.y);
	enemy->hp = EnemyArchetype_GetHP(Enemy_GetArchetype(enemy)) + ((Game_floor - 1) << 1);
	Enemy_SetTargetPlayer(enemy, 0);
}

void Enemy_Damage(Enemy *enemy, Entity *source, uint8_t amount){
	const EnemyArchetype *archetype;
	if(amount >= enemy->hp){
		Game_stats.enemyKills[Enemy_GetType(enemy)]++;
		Enemy_SetType(enemy, ENEMY_NONE);
		Sound_PlayEnemyAt(Sounds_Kill, enemy->entity.x, enemy->entity.y);
		ParticleSystemManager_CreateExplosion(enemy->entity.x, enemy->entity.y, true);
	}else{
		enemy->hp -= amount;
		Sound_PlayEnemyAt(Sounds_Hit, enemy->entity.x, enemy->entity.y);
		Enemy_SetState(enemy, ENEMY_STATE_STUNNED);
		archetype = Enemy_GetArchetype(enemy);
		enemy->frameDelay = EnemyArchetype_GetStunDuration(archetype);

		if(source == &Game_players[0].entity)
			Enemy_SetTargetPlayer(enemy, 0);
		else if(source == &Game_players[1].entity)
			Enemy_SetTargetPlayer(enemy, 1);
	}
}

static bool Enemy_CanSeePlayer(const Enemy *enemy, uint8_t playerId){
	Player *player;
	if(!Game_PlayerIsActive(playerId))
		return false;
	player = &Game_players[playerId];

	return Map_IsClearLine(enemy->entity.x, enemy->entity.y, player->entity.x, player->entity.y);
}

static bool Enemy_TryPickCell(Enemy *enemy, int8_t newX, int8_t newY){
	uint8_t n;

	if(Map_IsBlocked((uint8_t)newX, (uint8_t)newY))
		return false;
	if(Map_IsBlocked(enemy->targetCellX, (uint8_t)newY))
		return false;
	if(Map_IsBlocked((uint8_t)newX, enemy->targetCellY))
		return false;

	for(n = 0; n < ENEMY_MANAGER_MAX_ENEMIES; n++){
		Enemy *other = &EnemyManager_enemies[n];
		if(enemy != other && Enemy_IsValid(other)){
			if(other->targetCellX == (uint8_t)newX && other->targetCellY == (uint8_t)newY)
				return false;
		}
	}

	enemy->targetCellX = (uint8_t)newX;
	enemy->targetCellY = (uint8_t)newY;
	return true;
}

static bool Enemy_TryPickCells(Enemy *enemy, int8_t deltaX, int8_t deltaY){
	return Enemy_TryPickCell(enemy, enemy->targetCellX + deltaX, enemy->targetCellY + deltaY)
		|| Enemy_TryPickCell(enemy, enemy->targetCellX + deltaX, enemy->targetCellY)
		|| Enemy_TryPickCell(enemy, enemy->targetCellX, enemy->targetCellY + deltaY)
		|| Enemy_TryPickCell(enemy, enemy->targetCellX - deltaX, enemy->targetCellY + deltaY)
		|| Enemy_TryPickCell(enemy, enemy->targetCellX + deltaX, enemy->targetCellY - deltaY);
}

static uint8_t Enemy_GetPlayerCellDistance(const Enemy *enemy, uint8_t playerId){
	Player *player = &Game_players[playerId];
	uint8_t dx = CELL_FROM_WORLD(ABS(player->entity.x - enemy->entity.x));
	uint8_t dy = CELL_FROM_WORLD(ABS(player->entity.y - enemy->entity.y));
	return dx > dy ? dx : dy;
}

static void Enemy_PickNewTargetCell(Enemy *enemy){
	const EnemyArchetype *archetype = Enemy_GetArchetype(enemy);
	Player *target;
	int8_t deltaX;
	int8_t deltaY;
	uint8_t dodgeChance;

	if(!Game_PlayerIsActive(Enemy_GetTargetPlayer(enemy)))
		Enemy_SetTargetPlayer(enemy, 0);
	if(!Enemy_CanSeePlayer(enemy, Enemy_GetTargetPlayer(enemy)) && Enemy_CanSeePlayer(enemy, Enemy_GetTargetPlayer(enemy) ^ 1))
		Enemy_SetTargetPlayer(enemy, Enemy_GetTargetPlayer(enemy) ^ 1);

	target = &Game_players[Enemy_GetTargetPlayer(enemy)];
	deltaX = (int8_t)Clamp16(CELL_FROM_WORLD(target->entity.x) - enemy->targetCellX, -1, 1);
	deltaY = (int8_t)Clamp16(CELL_FROM_WORLD(target->entity.y) - enemy->targetCellY, -1, 1);
	dodgeChance = (uint8_t)Game_GetRandom();

	if(EnemyArchetype_GetIsRanged(archetype) && Enemy_GetPlayerCellDistance(enemy, Enemy_GetTargetPlayer(enemy)) < 3){
		deltaX = -deltaX;
		deltaY = -deltaY;
	}

	if(deltaX == 0){
		if(dodgeChance < 64)
			deltaX = -1;
		else if(dodgeChance < 128)
			deltaX = 1;
	}else if(deltaY == 0){
		if(dodgeChance < 64)
			deltaY = -1;
		else if(dodgeChance < 128)
			deltaY = 1;
	}

	Enemy_TryPickCells(enemy, deltaX, deltaY);
}

static void Enemy_StunMove(Enemy *enemy){
	(void)enemy;
}

static bool Enemy_TryMove(Enemy *enemy){
	const EnemyArchetype *archetype;
	Player *target;
	int16_t targetX;
	int16_t targetY;
	int16_t maxDelta;
	int16_t deltaX;
	int16_t deltaY;

	if(!Game_PlayerIsActive(Enemy_GetTargetPlayer(enemy)))
		Enemy_SetTargetPlayer(enemy, 0);

	if(Map_IsSolid(enemy->targetCellX, enemy->targetCellY))
		return false;

	archetype = Enemy_GetArchetype(enemy);
	target = &Game_players[Enemy_GetTargetPlayer(enemy)];
	targetX = WORLD_CELL_CENTER(enemy->targetCellX);
	targetY = WORLD_CELL_CENTER(enemy->targetCellY);
	maxDelta = EnemyArchetype_GetMovementSpeed(archetype) + ((Game_floor - 1) >> 2);
	deltaX = Clamp16(targetX - enemy->entity.x, -maxDelta, maxDelta);
	deltaY = Clamp16(targetY - enemy->entity.y, -maxDelta, maxDelta);

	enemy->entity.x += deltaX;
	enemy->entity.y += deltaY;

	if(Entity_IsOverlappingEntity(&enemy->entity, &target->entity)){
		if(!EnemyArchetype_GetIsRanged(archetype)){
			Player_Damage(target, EnemyArchetype_GetAttackStrength(archetype));
			if(target->hp == 0)
				Game_stats.killedBy = Enemy_GetType(enemy);

			Enemy_SetState(enemy, ENEMY_STATE_ATTACKING);
			enemy->frameDelay = EnemyArchetype_GetAttackDuration(archetype);
		}

		enemy->entity.x -= deltaX;
		enemy->entity.y -= deltaY;
		return false;
	}

	if(enemy->entity.x == targetX && enemy->entity.y == targetY)
		Enemy_PickNewTargetCell(enemy);
	return true;
}

static bool Enemy_FireProjectile(Enemy *enemy, uint8_t angle){
	return ProjectileManager_FireProjectile(&enemy->entity, enemy->entity.x, enemy->entity.y, angle) != NULL;
}

static bool Enemy_TryFireProjectile(Enemy *enemy){
	Player *target = &Game_players[Enemy_GetTargetPlayer(enemy)];
	int8_t deltaX = (target->entity.x - enemy->entity.x) / CELL_SIZE;
	int8_t deltaY = (target->entity.y - enemy->entity.y) / CELL_SIZE;

	if(deltaX == 0){
		if(deltaY < 0)
			return Enemy_FireProjectile(enemy, FIXED_ANGLE_270);
		else if(deltaY > 0)
			return Enemy_FireProjectile(enemy, FIXED_ANGLE_90);
	}else if(deltaY == 0){
		if(deltaX < 0)
			return Enemy_FireProjectile(enemy, FIXED_ANGLE_180);
		else if(deltaX > 0)
			return Enemy_FireProjectile(enemy, 0);
	}else if(deltaX == deltaY){
		if(deltaX > 0)
			return Enemy_FireProjectile(enemy, FIXED_ANGLE_45);
		return Enemy_FireProjectile(enemy, FIXED_ANGLE_180 + FIXED_ANGLE_45);
	}else if(deltaX == -deltaY){
		if(deltaX > 0)
			return Enemy_FireProjectile(enemy, FIXED_ANGLE_270 + FIXED_ANGLE_45);
		return Enemy_FireProjectile(enemy, FIXED_ANGLE_90 + FIXED_ANGLE_45);
	}

	return false;
}

static bool Enemy_ShouldFireProjectile(Enemy *enemy){
	uint8_t distance = Enemy_GetPlayerCellDistance(enemy, Enemy_GetTargetPlayer(enemy));
	uint8_t chance = 16 / (distance > 0 ? distance : 1);
	const EnemyArchetype *archetype = Enemy_GetArchetype(enemy);
	return EnemyArchetype_GetIsRanged(archetype)
		&& (Game_GetRandom() & 0xff) < chance
		&& Enemy_CanSeePlayer(enemy, Enemy_GetTargetPlayer(enemy));
}

static void Enemy_TickIndexed(Enemy *enemy, uint8_t enemyIndex){
	uint8_t n;

	if(Enemy_GetState(enemy) == ENEMY_STATE_STUNNED)
		Enemy_StunMove(enemy);

	if(enemy->frameDelay > 0){
		if((Game_globalTickFrame & 0xf) == 0)
			enemy->frameDelay--;
		return;
	}

	switch(Enemy_GetState(enemy)){
	case ENEMY_STATE_IDLE:
		// Map_IsClearLine() is one of the more expensive logic paths. Spread
		// idle enemy sight checks over four logic ticks so a room full of idle
		// enemies cannot all run line-of-sight tests on the same frame.
		if(((Game_globalTickFrame + enemyIndex) & 3) != 0)
			break;
		for(n = 0; n < 2; n++){
			if(Enemy_CanSeePlayer(enemy, n)){
				Sound_PlayEnemyAt(Sounds_SpotPlayer, enemy->entity.x, enemy->entity.y);
				Enemy_SetState(enemy, ENEMY_STATE_MOVING);
				Enemy_SetTargetPlayer(enemy, n);
				break;
			}
		}
		break;
	case ENEMY_STATE_MOVING:
		Enemy_TryMove(enemy);
		if(Enemy_ShouldFireProjectile(enemy)){
			if(Enemy_TryFireProjectile(enemy)){
				Sound_PlayEnemyAt(Sounds_Shoot, enemy->entity.x, enemy->entity.y);
				Enemy_SetState(enemy, ENEMY_STATE_ATTACKING);
				enemy->frameDelay = EnemyArchetype_GetAttackDuration(Enemy_GetArchetype(enemy));
			}
		}
		break;
	case ENEMY_STATE_ATTACKING:
		Enemy_SetState(enemy, ENEMY_STATE_MOVING);
		break;
	case ENEMY_STATE_STUNNED:
		Enemy_SetState(enemy, ENEMY_STATE_MOVING);
		break;
	default:
		break;
	}
}

void Enemy_Tick(Enemy *enemy){
	Enemy_TickIndexed(enemy, 0);
}

void EnemyManager_Init(void){
	uint8_t n;
	for(n = 0; n < ENEMY_MANAGER_MAX_ENEMIES; n++)
		Enemy_Clear(&EnemyManager_enemies[n]);
}

void EnemyManager_Update(void){
	uint8_t n;
	for(n = 0; n < ENEMY_MANAGER_MAX_ENEMIES; n++){
		if(Enemy_IsValid(&EnemyManager_enemies[n]))
			Enemy_TickIndexed(&EnemyManager_enemies[n], n);
	}
}

void EnemyManager_Draw(void){
	uint8_t n;
	for(n = 0; n < ENEMY_MANAGER_MAX_ENEMIES; n++){
		Enemy *enemy = &EnemyManager_enemies[n];
		if(Enemy_IsValid(enemy)){
			const EnemyArchetype *archetype;
			bool invert = Enemy_GetState(enemy) == ENEMY_STATE_STUNNED && (Renderer_globalRenderFrame & 1);
			int frameOffset = (Enemy_GetType(enemy) == ENEMY_BAT || Enemy_GetState(enemy) == ENEMY_STATE_MOVING) && (Game_globalTickFrame & 8) == 0 ? 32 : 0;
			archetype = Enemy_GetArchetype(enemy);
			uint8_t scale = Enemy_IsBoss(enemy) ? 120 : EnemyArchetype_GetSpriteScale(archetype);
			Renderer_DrawObject(EnemyArchetype_GetSpriteData(archetype) + frameOffset, enemy->entity.x, enemy->entity.y, scale, EnemyArchetype_GetSpriteAnchor(archetype), invert);
		}
	}
}

void EnemyManager_Spawn(EnemyType enemyType, int16_t x, int16_t y){
	uint8_t n;
	for(n = 0; n < ENEMY_MANAGER_MAX_ENEMIES; n++){
		if(!Enemy_IsValid(&EnemyManager_enemies[n])){
			Enemy_Init(&EnemyManager_enemies[n], enemyType, x, y);
			return;
		}
	}
}

void EnemyManager_SpawnBoss(void){
	Enemy *boss = &EnemyManager_enemies[0];
	Enemy_Init(boss, ENEMY_MAGE, WORLD_CELL_CENTER(MAP_WIDTH - 3), WORLD_CELL_CENTER(MAP_HEIGHT - 3));
	boss->flags |= ENEMY_FLAGS_BOSS;
	boss->hp = 220;
}

bool EnemyManager_HasBoss(void){
	uint8_t n;
	for(n = 0; n < ENEMY_MANAGER_MAX_ENEMIES; n++){
		Enemy *enemy = &EnemyManager_enemies[n];
		if(Enemy_IsValid(enemy) && Enemy_IsBoss(enemy))
			return true;
	}
	return false;
}

static EnemyType EnemyManager_SelectType(void){
	uint8_t roll = (uint8_t)Game_GetRandom();
	uint8_t floor = Game_floor;

	if(roll < (uint8_t)(136 - (floor << 3)))
		return ENEMY_SKELETON;
	if(roll < (uint8_t)(204 - (floor * 12)))
		return ENEMY_SPIDER;
	if(roll < (uint8_t)(248 - (floor << 3)))
		return ENEMY_BAT;
	return ENEMY_MAGE;
}

void EnemyManager_SpawnEnemies(void){
	uint8_t y;
	for(y = 0; y < MAP_HEIGHT; y++){
		uint8_t x;
		for(x = 0; x < MAP_WIDTH; x++){
			if(Map_GetCellSafe(x, y) == CELL_MONSTER){
				EnemyType type = EnemyManager_SelectType();
				EnemyManager_Spawn(type, WORLD_CELL_CENTER(x), WORLD_CELL_CENTER(y));
				Map_SetCell(x, y, CELL_EMPTY);
				break;
			}
		}
	}
}

Enemy *EnemyManager_GetOverlappingEnemyEntity(const Entity *entity){
	uint8_t n;
	for(n = 0; n < ENEMY_MANAGER_MAX_ENEMIES; n++){
		Enemy *enemy = &EnemyManager_enemies[n];
		if(Enemy_IsValid(enemy) && Entity_IsOverlappingEntity(&enemy->entity, entity))
			return enemy;
	}
	return NULL;
}

Enemy *EnemyManager_GetOverlappingEnemyPoint(int16_t x, int16_t y){
	uint8_t n;
	for(n = 0; n < ENEMY_MANAGER_MAX_ENEMIES; n++){
		Enemy *enemy = &EnemyManager_enemies[n];
		if(Enemy_IsValid(enemy) && Entity_IsOverlappingPoint(&enemy->entity, x, y))
			return enemy;
	}
	return NULL;
}
