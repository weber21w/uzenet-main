#include "Engine.h"
#include "Actor.h"
#include "Sounds.h"
#include "WolfSpi.h"
#include "WolfPak.h"
#include "Projectile.h"

#include "../DataHeaders/Data_Guard.h"
#include "../DataHeaders/Data_Dog.h"
#include "../DataHeaders/Data_SS.h"
#if WOLF3D_ENABLE_BOSS
#include "../DataHeaders/Data_BossFrames.h"
#endif
#if WOLF3D_ENABLE_OFFICER || WOLF3D_ENABLE_MUTANT
#include "../DataHeaders/Data_RegisteredEnemyFrames.h"
#endif
#include "TileTypes.h"

#define WOLF3D_FULL_SIZE_SPRITE_SCALE_DIVISOR CELL_SIZE
#define WOLF3D_BOSS_DEATH_FIRST_FRAME 5
#define WOLF3D_BOSS_DEATH_LAST_FRAME 7

enum BossAttackKind
{
	BossAttack_Chaingun,
	BossAttack_Syringe,
	BossAttack_Rocket,
	BossAttack_ChaingunRocket,
	BossAttack_MagicOrb
};

static uint8_t Actor_effectiveBossId(const Actor* self);
static uint16_t Actor_bossHpForDifficulty(const Actor* self);
static bool Actor_bossDropsKey(const Actor* self);
static uint8_t Actor_bossAttackKind(const Actor* self);

static bool Actor_isHitlerMechPhaseOne(const Actor* self)
{
#if WOLF3D_ENABLE_BOSS && WOLF3D_BOSS_SLOT_COUNT > WOLF3D_BOSS_HITLER_PHASE2_SLOT
	return self->type == ActorType_Boss
		&& self->flags.bossPhase2 == 0
		&& Engine_currentBossId() == WOLF3D_BOSS_HITLER_MECH_SLOT;
#else
	(void)self;
	return false;
#endif
}

static void Actor_transformHitlerMechToPhase2(Actor* self)
{
#if WOLF3D_ENABLE_BOSS && WOLF3D_BOSS_SLOT_COUNT > WOLF3D_BOSS_HITLER_PHASE2_SLOT
	if(!Actor_isHitlerMechPhaseOne(self))
	{
		Actor_switchState(self, ActorState_Dead);
		return;
	}

	WolfPak_loadBossSpriteToSpi(WOLF3D_BOSS_HITLER_PHASE2_SLOT);
	self->flags.bossPhase2 = 1;
	self->hp = (int16_t)Actor_bossHpForDifficulty(self);
	self->flags.alive = 1;
	self->flags.seesPlayer = 1;
	Actor_switchState(self, ActorState_Active);
#else
	Actor_switchState(self, ActorState_Dead);
#endif
}

static uint8_t Actor_deadFrame(const Actor* self)
{
	return (self->type == ActorType_Boss) ? WOLF3D_BOSS_DEATH_LAST_FRAME : 9;
}

static void Actor_setDirectionFromDelta(Actor* self, int8_t dx, int8_t dz)
{
	if(dx < 0)
	{
		if(dz < 0)
		{
			self->direction = ActorFacing_NorthWest;
		}
		else if(dz > 0)
		{
			self->direction = ActorFacing_SouthWest;
		}
		else
		{
			self->direction = ActorFacing_West;
		}
	}
	else if(dx > 0)
	{
		if(dz < 0)
		{
			self->direction = ActorFacing_NorthEast;
		}
		else if(dz > 0)
		{
			self->direction = ActorFacing_SouthEast;
		}
		else
		{
			self->direction = ActorFacing_East;
		}
	}
	else if(dz < 0)
	{
		self->direction = ActorFacing_North;
	}
	else if(dz > 0)
	{
		self->direction = ActorFacing_South;
	}
}

static void Actor_getDirectionVector(uint8_t direction, int8_t* dx, int8_t* dz)
{
	switch(direction)
	{
	case ActorFacing_North:
		*dx = 0;
		*dz = -1;
		break;
	case ActorFacing_NorthEast:
		*dx = 1;
		*dz = -1;
		break;
	case ActorFacing_East:
		*dx = 1;
		*dz = 0;
		break;
	case ActorFacing_SouthEast:
		*dx = 1;
		*dz = 1;
		break;
	case ActorFacing_South:
		*dx = 0;
		*dz = 1;
		break;
	case ActorFacing_SouthWest:
		*dx = -1;
		*dz = 1;
		break;
	case ActorFacing_West:
		*dx = -1;
		*dz = 0;
		break;
	case ActorFacing_NorthWest:
	default:
		*dx = -1;
		*dz = -1;
		break;
	}
}

static uint8_t Actor_directionalFrame(Actor* self, uint8_t frameCount)
{
	int8_t fx;
	int8_t fz;
	int16_t vx;
	int16_t vz;
	int16_t dot;
	int16_t cross;
	int16_t absCross;

	if(frameCount < 16)
	{
		return self->frame;
	}

	if(self->state != ActorState_Idle && self->state != ActorState_Active)
	{
		return self->frame;
	}

	Actor_getDirectionVector(self->direction, &fx, &fz);
	vx = (int16_t)(engine.player.x - self->x);
	vz = (int16_t)(engine.player.z - self->z);
	dot = (int16_t)((fx * vx) + (fz * vz));
	cross = (int16_t)((fx * vz) - (fz * vx));
	absCross = mabs(cross);

	if(dot > absCross)
	{
		return (uint8_t)(self->frame > 2 ? 1 : self->frame);
	}

	if((int16_t)(-dot) > absCross)
	{
		return (uint8_t)(10 + (self->frame & 1));
	}

#if WOLF3D_FLIP_DIRECTIONAL_SPRITE_SIDES
	/*
	 * The directional sprite frame set's left/right labels are opposite the
	 * previous cross-product mapping.  Keep this switchable because all
	 * directional enemies share this path, and visual verification on hardware
	 * is easier than guessing from the packed frame order.
	 */
	if(cross >= 0)
	{
		return (uint8_t)(dot >= 0 ? 15 : 13);
	}

	return (uint8_t)(dot >= 0 ? 14 : 12);
#else
	if(cross >= 0)
	{
		return (uint8_t)(dot >= 0 ? 14 : 12);
	}

	return (uint8_t)(dot >= 0 ? 15 : 13);
#endif
}

static bool Actor_shouldRefreshLineOfSight(Actor* self)
{
#if WOLF3D_ACTOR_LOS_THROTTLE
	uint8_t slot = self->spawnId;
	return ((engine.frameCount + slot) & WOLF3D_ACTOR_LOS_FRAME_MASK) == 0;
#else
	(void)self;
	return true;
#endif
}

static int32_t Actor_playerDistanceSquared(Actor* self, const Player* player)
{
	int16_t dx = (int16_t)(player->x - self->x);
	int16_t dz = (int16_t)(player->z - self->z);
	return ((int32_t)dx * dx) + ((int32_t)dz * dz);
}

static Player* Actor_getNearestLivePlayer(Actor* self)
{
	Player* best = NULL;
	int32_t bestDist = 0;
	uint8_t count = (engine.playerCount > 1 && engine.remotePlayerActive) ? 2u : 1u;

	/* Canonical slot order is required for equal-distance ties in lockstep. */
	for(uint8_t slot = 0; slot < count; slot++)
	{
		Player* candidate = Engine_playerForNetworkSlot(slot);
		if(candidate->hp > 0)
		{
			int32_t dist = Actor_playerDistanceSquared(self, candidate);
			if(best == NULL || dist < bestDist)
			{
				best = candidate;
				bestDist = dist;
			}
		}
	}

	return best;
}

static bool Actor_hasLineToPlayer(Actor* self, const Player* player)
{
	return Map_isClearLine(&engine.map, self->x, self->z, player->x, player->z) ? true : false;
}

static void Actor_refreshLineOfSight(Actor* self)
{
	Player* target = Actor_getNearestLivePlayer(self);

	if(target == NULL)
	{
		self->flags.seesPlayer = 0;
		return;
	}

#if WOLF3D_ACTOR_LOS_THROTTLE
	if(Actor_shouldRefreshLineOfSight(self))
	{
		self->flags.seesPlayer = Actor_hasLineToPlayer(self, target) ? 1 : 0;
	}
#else
	self->flags.seesPlayer = Actor_hasLineToPlayer(self, target) ? 1 : 0;
#endif
}

static uint8_t Actor_effectiveBossId(const Actor* self)
{
	uint8_t bossId;

	if(self->type != ActorType_Boss)
	{
		return WOLF3D_BOSS_HANS_SLOT;
	}

	bossId = Engine_currentBossId();
#if WOLF3D_ENABLE_BOSS && WOLF3D_BOSS_SLOT_COUNT > WOLF3D_BOSS_HITLER_PHASE2_SLOT
	if(self->flags.bossPhase2)
	{
		bossId = WOLF3D_BOSS_HITLER_PHASE2_SLOT;
	}
#endif
	return bossId;
}

static uint16_t Actor_hpBySkill(uint16_t baby, uint16_t easy, uint16_t medium, uint16_t hard)
{
	switch(engine.difficulty)
	{
	case Difficulty_Baby:
		return baby;
	case Difficulty_Easy:
		return easy;
	case Difficulty_Hard:
		return hard;
	case Difficulty_Medium:
	default:
		return medium;
	}
}

static uint16_t Actor_bossHpForDifficulty(const Actor* self)
{
	switch(Actor_effectiveBossId(self))
	{
	case WOLF3D_BOSS_SCHABBS_SLOT:
		return Actor_hpBySkill(850, 950, 1550, 2400);
	case WOLF3D_BOSS_HITLER_MECH_SLOT:
		return Actor_hpBySkill(800, 950, 1050, 1200);
	case WOLF3D_BOSS_HITLER_PHASE2_SLOT:
		return Actor_hpBySkill(500, 700, 800, 900);
	case WOLF3D_BOSS_HANS_SLOT:
	case WOLF3D_BOSS_OTTO_SLOT:
	case WOLF3D_BOSS_GRETEL_SLOT:
	case WOLF3D_BOSS_GENERAL_SLOT:
	default:
		return Actor_hpBySkill(850, 950, 1050, 1200);
	}
}

static bool Actor_bossDropsKey(const Actor* self)
{
	uint8_t bossId = Actor_effectiveBossId(self);
	return bossId == WOLF3D_BOSS_HANS_SLOT || bossId == WOLF3D_BOSS_GRETEL_SLOT;
}

static uint8_t Actor_bossAttackKind(const Actor* self)
{
	if(self->type == ActorType_FakeHitler)
	{
		return BossAttack_MagicOrb;
	}
	switch(Actor_effectiveBossId(self))
	{
	case WOLF3D_BOSS_SCHABBS_SLOT:
		return BossAttack_Syringe;
	case WOLF3D_BOSS_OTTO_SLOT:
		return BossAttack_Rocket;
	case WOLF3D_BOSS_GENERAL_SLOT:
		return BossAttack_ChaingunRocket;
	case WOLF3D_BOSS_HANS_SLOT:
	case WOLF3D_BOSS_HITLER_MECH_SLOT:
	case WOLF3D_BOSS_HITLER_PHASE2_SLOT:
	case WOLF3D_BOSS_GRETEL_SLOT:
	default:
		return BossAttack_Chaingun;
	}
}


static uint8_t Actor_randomGuardDeathSound(void)
{
	switch(getRandomNumber() & 0x3)
	{
	case 0:
		return Sound_EnemyDeath2;
	case 1:
		return Sound_EnemyDeath3;
	default:
		return Sound_EnemyDeath;
	}
}
void Actor_init(Actor* self, uint8_t id, uint8_t actorType, int8_t cellX, int8_t cellZ){
	self->spawnId = id;
	self->type = actorType;
	self->state = ActorState_Idle;
	self->x = CELL_TO_WORLD(cellX) + CELL_SIZE / 2;
	self->z = CELL_TO_WORLD(cellZ) + CELL_SIZE / 2;
	self->targetCellX = cellX;
	self->targetCellZ = cellZ;
	switch(actorType)
	{
	case ActorType_Dog:
		self->hp = 1;
		break;
	case ActorType_SS:
		self->hp = 100;
		break;
#if WOLF3D_ENABLE_OFFICER
	case ActorType_Officer:
		self->hp = 50;
		break;
#endif
#if WOLF3D_ENABLE_MUTANT
	case ActorType_Mutant:
		self->hp = 70;
		break;
#endif
	case ActorType_Boss:
#if WOLF3D_ENABLE_BOSS
		self->hp = (int16_t)Actor_bossHpForDifficulty(self);
#else
		self->hp = 25;
#endif
		break;
	case ActorType_FakeHitler:
		self->hp = 200;
		break;
	default:
		self->hp = 25;
		break;
	}
	self->frame = 0;
	self->direction = ActorFacing_South;
	self->flags.persistent = (actorType == ActorType_Boss) ? 1 : 0;
	self->flags.frozen = 0;
	self->flags.alive = 1;
	self->flags.seesPlayer = 0;
	self->flags.bossPhase2 = 0;
}
void Actor_update(Actor* self){
	if(self->type == ActorType_Empty)
		return;

	self->flags.frozen = 0;

	Actor_refreshLineOfSight(self);

	bool updateFrame = (engine.frameCount & 0x3) == 0;

	switch(self->state)
	{
	case ActorState_Idle:
		if(self->flags.seesPlayer)
		{
			if(self->type == ActorType_Dog)
			{
				Platform_playEnemySoundAt(Sound_DogBark, self->x, self->z);
			}
			else if(self->type == ActorType_Boss || self->type == ActorType_FakeHitler)
			{
				Platform_playEnemySoundAt(Sound_BossActive, self->x, self->z);
			}
			else if(self->type == ActorType_SS)
			{
				Platform_playEnemySoundAt(Sound_SSAlert, self->x, self->z);
			}
#if WOLF3D_ENABLE_OFFICER
			else if(self->type == ActorType_Officer)
			{
				Platform_playEnemySoundAt(Sound_GuardAlert, self->x, self->z);
			}
#endif
#if WOLF3D_ENABLE_MUTANT
			else if(self->type == ActorType_Mutant)
			{
				Platform_playEnemySoundAt(Sound_SSAlert, self->x, self->z);
			}
#endif
			else
			{
				Platform_playEnemySoundAt(Sound_GuardAlert, self->x, self->z);
			}
			Actor_switchState(self, ActorState_Active);
		}
		break;
	case ActorState_Active:
	{
		bool movementSucceeded = Actor_tryMove(self);
		if(movementSucceeded)
		{
			self->frame = (engine.frameCount >> 2) & 0x3;
			if(self->frame == 3)
				self->frame = 1;
		}
		else
		{
			self->frame = 1;
		}
		if(Actor_shouldShootPlayer(self, movementSucceeded))
		{
			Actor_switchState(self, ActorState_Aiming);
		}
	}
		break;
	case ActorState_Aiming:
		if(updateFrame)
		{
			Actor_switchState(self, ActorState_Shooting);
		}
		break;
	case ActorState_Shooting:
		if(updateFrame)
		{
			Actor_shootPlayer(self);
			Actor_switchState(self, ActorState_Recoiling);
		}
		break;
	case ActorState_Recoiling:
		if(updateFrame)
		{
			if((self->type == ActorType_Boss || self->type == ActorType_FakeHitler) && self->flags.seesPlayer)
			{
				Actor_switchState(self, ActorState_Shooting);
			}
			else if(self->type == ActorType_SS && (getRandomNumber() & 0x3) && self->flags.seesPlayer)
			{
				Actor_switchState(self, ActorState_Shooting);
			}
			else
			{
				Actor_switchState(self, ActorState_Active);
			}
		}
		break;
	case ActorState_Injured:
		if(updateFrame)
		{
			Actor_switchState(self, ActorState_Active);
		}
		break;
	case ActorState_Dying:
		if(updateFrame)
		{
			if(self->type == ActorType_Boss)
			{
				if(self->frame < WOLF3D_BOSS_DEATH_LAST_FRAME)
				{
					self->frame++;
				}
				else if(Actor_isHitlerMechPhaseOne(self))
				{
					Actor_transformHitlerMechToPhase2(self);
				}
				else
				{
					Actor_switchState(self, ActorState_Dead);
				}
			}
			else
			{
				self->frame++;
				if(self->frame == 9)
					Actor_switchState(self, ActorState_Dead);
			}
		}
		break;
	case ActorState_Dead:
		break;
	default:
		self->frame = 0;
		break;
	}
}
void Actor_draw(Actor* self){
	uint8_t frame;

	switch(self->type)
	{
	case ActorType_Dog:
		frame = Actor_directionalFrame(self, 16);
		Renderer_queueActorSpriteSpiScaled(&engine.renderer, &Data_dogSprite_frames[frame], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_DOG_ADDR, self->x, self->z, WOLF3D_FULL_SIZE_SPRITE_SCALE_DIVISOR, self->state != ActorState_Dead);
		break;
	case ActorType_SS:
		frame = Actor_directionalFrame(self, 16);
		Renderer_queueActorSpriteSpiScaled(&engine.renderer, &Data_ssSprite_frames[frame], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_SS_ADDR, self->x, self->z, WOLF3D_FULL_SIZE_SPRITE_SCALE_DIVISOR, self->state != ActorState_Dead);
		break;
#if WOLF3D_ENABLE_OFFICER
	case ActorType_Officer:
		frame = Actor_directionalFrame(self, 16);
		Renderer_queueActorSpriteSpiScaled(&engine.renderer, &Data_officerSprite_frames[frame], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_ENEMY_OFFICER_ADDR, self->x, self->z, WOLF3D_FULL_SIZE_SPRITE_SCALE_DIVISOR, self->state != ActorState_Dead);
		break;
#endif
#if WOLF3D_ENABLE_MUTANT
	case ActorType_Mutant:
		frame = Actor_directionalFrame(self, 16);
		Renderer_queueActorSpriteSpiScaled(&engine.renderer, &Data_mutantSprite_frames[frame], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_ENEMY_MUTANT_ADDR, self->x, self->z, WOLF3D_FULL_SIZE_SPRITE_SCALE_DIVISOR, self->state != ActorState_Dead);
		break;
#endif
	case ActorType_Boss:
#if WOLF3D_ENABLE_BOSS
		Renderer_queueActorSpriteSpiScaled(&engine.renderer, &Data_bossSprite_frames[self->frame], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_BOSS_SPRITE_ADDR, self->x, self->z, WOLF3D_FULL_SIZE_SPRITE_SCALE_DIVISOR, self->state != ActorState_Dead);
#else
		frame = Actor_directionalFrame(self, 16);
		Renderer_queueActorSpriteSpiScaled(&engine.renderer, &Data_guardSprite_frames[frame], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_GUARD_ADDR, self->x, self->z, CELL_SIZE, self->state != ActorState_Dead);
#endif
		break;
	case ActorType_FakeHitler:
		frame = Actor_directionalFrame(self, 16);
		Renderer_queueActorSpriteSpiScaled(&engine.renderer, &Data_ssSprite_frames[frame], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_SS_ADDR, self->x, self->z, WOLF3D_FULL_SIZE_SPRITE_SCALE_DIVISOR, self->state != ActorState_Dead);
		break;
	case ActorType_Guard:
	default:
		frame = Actor_directionalFrame(self, 16);
		Renderer_queueActorSpriteSpiScaled(&engine.renderer, &Data_guardSprite_frames[frame], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_GUARD_ADDR, self->x, self->z, CELL_SIZE, self->state != ActorState_Dead);
		break;
	}
}
void Actor_updateFrozenState(Actor* self){
	self->flags.frozen = 0;
}

void Actor_damage(Actor* self, int amount){
	bool hitlerPhaseOneDeath;
	Player* scorePlayer = Engine_playerForNetworkSlot(0);

	if(self->hp == 0)
		return;

	if(amount > self->hp)
	{
		self->hp = 0;
	}
	else self->hp -= amount;

	if(self->hp == 0)
	{
		hitlerPhaseOneDeath = Actor_isHitlerMechPhaseOne(self);
		Actor_switchState(self, ActorState_Dying);

		if(hitlerPhaseOneDeath)
		{
			/* The mech death frames are the phase-transition animation.  Do not
			 * count the boss as killed, award the key, or drop the exit key until
			 * the no-suit Hitler form is killed. */
			Platform_playEnemySoundAt(Sound_BossDeath, self->x, self->z);
			return;
		}

		if(scorePlayer->enemiesKilled < 255)
		{
			scorePlayer->enemiesKilled++;
		}
		if(self->type == ActorType_Dog)
		{
			Platform_playEnemySoundAt(Sound_DogDeath, self->x, self->z);
			Player_givePoints(scorePlayer, 200);
		}
		else if(self->type == ActorType_SS)
		{
			Platform_playEnemySoundAt(Sound_SSDeath, self->x, self->z);
			Player_givePoints(scorePlayer, 500);
			Actor_dropItem(self, Tile_Item_MachineGun);
		}
#if WOLF3D_ENABLE_OFFICER
		else if(self->type == ActorType_Officer)
		{
			Platform_playEnemySoundAt(Actor_randomGuardDeathSound(), self->x, self->z);
			Player_givePoints(scorePlayer, 400);
			Actor_dropItem(self, Tile_Item_Clip);
		}
#endif
#if WOLF3D_ENABLE_MUTANT
		else if(self->type == ActorType_Mutant)
		{
			Platform_playEnemySoundAt(Sound_SSDeath, self->x, self->z);
			Player_givePoints(scorePlayer, 700);
		}
#endif
		else if(self->type == ActorType_FakeHitler)
		{
			Platform_playEnemySoundAt(Sound_BossDeath, self->x, self->z);
			Player_givePoints(scorePlayer, 2000);
		}
		else if(self->type == ActorType_Boss)
		{
			Platform_playEnemySoundAt(Sound_BossDeath, self->x, self->z);
			Player_givePoints(scorePlayer, 5000);
			if(Actor_bossDropsKey(self))
			{
				Actor_dropItem(self, Tile_Item_Key1);
			}
			else
			{
				Engine_startBossVictory(Actor_effectiveBossId(self));
			}
		}
		else
		{
			Platform_playEnemySoundAt(Actor_randomGuardDeathSound(), self->x, self->z);
			Player_givePoints(scorePlayer, 100);
			Actor_dropItem(self, Tile_Item_Clip);
		}
	}
	else
	{
		Platform_playEnemySoundAt(Sound_HitEnemy, self->x, self->z);
		if(self->type != ActorType_Dog && self->type != ActorType_Boss && self->type != ActorType_FakeHitler)
		{
			Actor_switchState(self, ActorState_Injured);
		}
	}
}
void Actor_switchState(Actor* self, uint8_t newState){
	self->state = newState;

	switch(newState)
	{
	case ActorState_Injured:
		self->frame = 5;
		break;
	case ActorState_Dying:
		self->frame = 5;
		break;
	case ActorState_Dead:
		self->frame = Actor_deadFrame(self);
		break;
	case ActorState_Aiming:
	case ActorState_Recoiling:
		self->frame = 3;
		break;
	case ActorState_Shooting:
		self->frame = 4;
		if(self->type == ActorType_Dog)
		{
			Platform_playEnemySoundAt(Sound_DogAttack, self->x, self->z);
		}
		else if(self->type == ActorType_SS)
		{
			Platform_playEnemySoundAt(Sound_SSAttack, self->x, self->z);
		}
		else if(self->type == ActorType_Boss || self->type == ActorType_FakeHitler)
		{
			Platform_playEnemySoundAt(Sound_BossAttack, self->x, self->z);
		}
#if WOLF3D_ENABLE_OFFICER
		else if(self->type == ActorType_Officer)
		{
			Platform_playEnemySoundAt(Sound_GuardAttack, self->x, self->z);
		}
#endif
#if WOLF3D_ENABLE_MUTANT
		else if(self->type == ActorType_Mutant)
		{
			Platform_playEnemySoundAt(Sound_SSAttack, self->x, self->z);
		}
#endif
		else
		{
			Platform_playEnemySoundAt(Sound_GuardAttack, self->x, self->z);
		}
		break;
	default:
		break;
	}
}
void Actor_dropItem(Actor* self, uint8_t itemType){
	int cellX = WORLD_TO_CELL(self->x);
	int cellZ = WORLD_TO_CELL(self->z);

	if(Actor_tryDropItem(self, itemType, cellX, cellZ))
		return;

	for(int i = cellX - 1; i < cellX + 1; i++)
	{
		for(int j = cellZ - 1; j < cellZ + 1; j++)
		{
			if(Actor_tryDropItem(self, itemType, i, j))
				return;
		}
	}
}
bool Actor_tryDropItem(Actor* self, uint8_t itemType, int cellX, int cellZ){
	uint8_t tile = Map_getTile(&engine.map, cellX, cellZ);
	if(tile == 0)
	{
		Map_placeItem(&engine.map, itemType, cellX, cellZ, DYNAMIC_ITEM_ID);
		return true;
	}
	return false;
}
static bool Actor_isCollidingWithPlayer(Actor* self, const Player* player)
{
	return self->x >= player->x - MIN_ACTOR_DISTANCE && self->x <= player->x + MIN_ACTOR_DISTANCE
		&& self->z >= player->z - MIN_ACTOR_DISTANCE && self->z <= player->z + MIN_ACTOR_DISTANCE;
}

bool Actor_isPlayerColliding(Actor* self){
	if(engine.player.hp > 0 && Actor_isCollidingWithPlayer(self, &engine.player))
	{
		return true;
	}
	if(engine.playerCount > 1 && engine.remotePlayerActive && engine.remotePlayer.hp > 0 && Actor_isCollidingWithPlayer(self, &engine.remotePlayer))
	{
		return true;
	}
	return false;
}
bool Actor_tryMove(Actor* self){
	int movement = (self->type == ActorType_Dog) ? 2 : 1;

	if(Map_isBlocked(&engine.map, self->targetCellX, self->targetCellZ))
	{
		if(self->type != ActorType_Dog)
		{
			Map_openDoorsAt(&engine.map, self->targetCellX, self->targetCellZ, Direction_None);
		}
		return false;
	}

	int16_t targetX = CELL_TO_WORLD(self->targetCellX) + CELL_SIZE / 2;
	int16_t targetZ = CELL_TO_WORLD(self->targetCellZ) + CELL_SIZE / 2;

	int8_t deltaX = clamp(targetX - self->x, -movement, movement);
	int8_t deltaZ = clamp(targetZ - self->z, -movement, movement);

	if(deltaX != 0 || deltaZ != 0)
	{
		Actor_setDirectionFromDelta(self, deltaX, deltaZ);
	}

	self->x += deltaX;
	self->z += deltaZ;

	if(Actor_isPlayerColliding(self))
	{
		self->x -= deltaX;
		self->z -= deltaZ;
		return false;
	}

	if(self->x == targetX && self->z == targetZ)
	{
		Actor_pickNewTargetCell(self);
	}
	return true;
}
bool Actor_tryPickCell(Actor* self, int8_t newX, int8_t newZ){
	if(Map_isBlocked(&engine.map, newX, newZ) && !Map_isDoor(&engine.map, newX, newZ))
		return false;
	if(Map_isBlocked(&engine.map, self->targetCellX, newZ) && !Map_isDoor(&engine.map, self->targetCellX, newZ))
		return false;
	if(Map_isBlocked(&engine.map, newX, self->targetCellZ) && !Map_isDoor(&engine.map, newX, self->targetCellZ))
		return false;

	int8_t oldX = (int8_t)self->targetCellX;
	int8_t oldZ = (int8_t)self->targetCellZ;
	if(World_tryMoveActorTarget(self->spawnId, self, newX, newZ))
	{
		Actor_setDirectionFromDelta(self, (int8_t)(newX - oldX), (int8_t)(newZ - oldZ));
		return true;
	}

	return false;
}
bool Actor_tryPickCells(Actor* self, int8_t deltaX, int8_t deltaZ){
	return Actor_tryPickCell(self, self->targetCellX + deltaX, self->targetCellZ + deltaZ)
		|| Actor_tryPickCell(self, self->targetCellX + deltaX, self->targetCellZ)
		|| Actor_tryPickCell(self, self->targetCellX, self->targetCellZ + deltaZ)
		|| Actor_tryPickCell(self, self->targetCellX - deltaX, self->targetCellZ + deltaZ)
		|| Actor_tryPickCell(self, self->targetCellX + deltaX, self->targetCellZ - deltaZ);
}
void Actor_pickNewTargetCell(Actor* self){
	Player* target = Actor_getNearestLivePlayer(self);
	int8_t deltaX;
	int8_t deltaZ;
	uint8_t dodgeChance = getRandomNumber();

	if(target == NULL)
	{
		return;
	}

	deltaX = clamp(WORLD_TO_CELL(target->x) - self->targetCellX, -1, 1);
	deltaZ = clamp(WORLD_TO_CELL(target->z) - self->targetCellZ, -1, 1);

	if(deltaX == 0)
	{
		if(dodgeChance < 64)
		{
			deltaX = -1;
		}
		else if(dodgeChance < 128)
		{
			deltaX = 1;
		}
	}
	else if(deltaZ == 0)
	{
		if(dodgeChance < 64)
		{
			deltaZ = -1;
		}
		else if(dodgeChance < 128)
		{
			deltaZ = 1;
		}
	}

	Actor_tryPickCells(self, deltaX, deltaZ);
}
static int8_t Actor_getPlayerCellDistance(Actor* self, const Player* player){
	int8_t dx = WORLD_TO_CELL(mabs(player->x - self->x));
	int8_t dz = WORLD_TO_CELL(mabs(player->z - self->z));
	return max(dx, dz);
}
bool Actor_shouldShootPlayer(Actor* self, bool movementSucceeded){
	if(self->flags.seesPlayer)
	{
		Player* target = Actor_getNearestLivePlayer(self);
		int8_t dist;
		if(target == NULL || !Actor_hasLineToPlayer(self, target))
		{
			return false;
		}
		dist = Actor_getPlayerCellDistance(self, target);
		if(self->type == ActorType_Dog)
		{
			return dist == 1 && !movementSucceeded;
		}

		int chance = 16 / max(dist, 1);
		if(self->type == ActorType_Boss || self->type == ActorType_FakeHitler)
		{
			chance = 64 / max(dist, 1);
		}

		return getRandomNumber() < chance;
	}
	return false;
}
void Actor_shootPlayer(Actor* self){
	Player* target = Actor_getNearestLivePlayer(self);
	int8_t dist;
	int hitchance;

	if(target == NULL || !Actor_hasLineToPlayer(self, target))
	{
		self->flags.seesPlayer = 0;
		return;
	}

	dist = Actor_getPlayerCellDistance(self, target);
	hitchance = self->type == ActorType_Dog ? 180 : 256 - dist * 16;

	if(self->type == ActorType_Dog && dist > 1)
	{
		return;
	}

#if WOLF3D_ENABLE_PROJECTILES
	if(self->type == ActorType_Boss || self->type == ActorType_FakeHitler)
	{
		switch(Actor_bossAttackKind(self))
		{
		case BossAttack_Syringe:
			Projectile_spawnToward(ProjectileType_Syringe, ProjectileOwner_Enemy, self->x, self->z, target->x, target->z, 20);
			return;
		case BossAttack_Rocket:
			Projectile_spawnToward(ProjectileType_Rocket, ProjectileOwner_Enemy, self->x, self->z, target->x, target->z, 40);
			return;
		case BossAttack_MagicOrb:
			Projectile_spawnToward(ProjectileType_MagicOrb, ProjectileOwner_Enemy, self->x, self->z, target->x, target->z, 16);
			return;
		case BossAttack_ChaingunRocket:
			Projectile_spawnToward(ProjectileType_Rocket, ProjectileOwner_Enemy, self->x, self->z, target->x, target->z, 32);
			break;
		case BossAttack_Chaingun:
		default:
			break;
		}
	}
#endif

	if(getRandomNumber() < hitchance)
	{
		uint8_t damage;

		if(self->type == ActorType_Dog)
            damage = getRandomNumber() >> 4;
        else if(dist < 2)
			damage = getRandomNumber() >> 2;
		else if(dist < 4)
			damage = getRandomNumber() >> 3;
		else
			damage = getRandomNumber() >> 4;

		if(self->type == ActorType_Boss)
		{
			switch(Actor_bossAttackKind(self))
			{
			case BossAttack_ChaingunRocket:
				damage = (uint8_t)(damage + (getRandomNumber() >> 4));
				break;
			case BossAttack_Chaingun:
			default:
				damage = (uint8_t)(damage + (getRandomNumber() >> 4));
				break;
			}
		}

		if(damage > 0)
		{
			Player_damageFrom(target, damage, self->x, self->z);
			if(target->hp == 0)
			{
				target->killer = self->spawnId;
			}
		}
	}
}
