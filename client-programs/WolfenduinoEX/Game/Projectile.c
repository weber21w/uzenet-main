#include "Engine.h"
#include "Projectile.h"
#include "Actor.h"
#include "FixedMath.h"
#include "Sounds.h"
#include "TileTypes.h"
#include "World.h"
#include "Map.h"
#include "Platform.h"
#include "WolfSpi.h"

#include "../DataHeaders/Data_Projectiles.h"

#ifndef WOLF3D_PROJECTILE_ROCKET_SPEED
#define WOLF3D_PROJECTILE_ROCKET_SPEED 16
#endif
#ifndef WOLF3D_PROJECTILE_SYRINGE_SPEED
#define WOLF3D_PROJECTILE_SYRINGE_SPEED 7
#endif
#ifndef WOLF3D_PROJECTILE_FLAME_SPEED
#define WOLF3D_PROJECTILE_FLAME_SPEED 12
#endif
#ifndef WOLF3D_PROJECTILE_MAGIC_SPEED
#define WOLF3D_PROJECTILE_MAGIC_SPEED 4
#endif
#ifndef WOLF3D_PROJECTILE_SCALE_DIV
#define WOLF3D_PROJECTILE_SCALE_DIV 32
#endif
#ifndef WOLF3D_EXPLOSION_SCALE_DIV
#define WOLF3D_EXPLOSION_SCALE_DIV 24
#endif
#ifndef WOLF3D_FLAME_SCALE_DIV
#define WOLF3D_FLAME_SCALE_DIV 28
#endif

static Projectile Projectiles[WOLF3D_MAX_PROJECTILES];

static uint8_t Projectile_speedForType(uint8_t type)
{
	switch(type)
	{
	case ProjectileType_Syringe:
		return WOLF3D_PROJECTILE_SYRINGE_SPEED;
	case ProjectileType_Flame:
		return WOLF3D_PROJECTILE_FLAME_SPEED;
	case ProjectileType_MagicOrb:
		return WOLF3D_PROJECTILE_MAGIC_SPEED;
	case ProjectileType_Rocket:
	default:
		return WOLF3D_PROJECTILE_ROCKET_SPEED;
	}
}

static uint8_t Projectile_lifeForType(uint8_t type)
{
	switch(type)
	{
	case ProjectileType_Explosion:
		return 12;
	case ProjectileType_Flame:
		return 18;
	case ProjectileType_MagicOrb:
		return 60;
	case ProjectileType_Syringe:
		return 70;
	case ProjectileType_Rocket:
	default:
		return 80;
	}
}

static void Projectile_spawnExplosion(int16_t x, int16_t z)
{
	for(uint8_t i = 0; i < WOLF3D_MAX_PROJECTILES; i++)
	{
		if(Projectiles[i].type == ProjectileType_None)
		{
			Projectiles[i].x = x;
			Projectiles[i].z = z;
			Projectiles[i].dx = 0;
			Projectiles[i].dz = 0;
			Projectiles[i].type = ProjectileType_Explosion;
			Projectiles[i].owner = ProjectileOwner_Enemy;
			Projectiles[i].life = Projectile_lifeForType(ProjectileType_Explosion);
			Projectiles[i].frame = 0;
			Projectiles[i].damage = 0;
			Platform_playSound(Sound_HitEnemy);
			return;
		}
	}
}

static void Projectile_remove(Projectile* p)
{
	p->type = ProjectileType_None;
}

static bool Projectile_hitPlayer(Projectile* p, Player* player)
{
	return player->hp > 0
		&& p->x >= player->x - ACTOR_HITBOX_SIZE / 2
		&& p->x <= player->x + ACTOR_HITBOX_SIZE / 2
		&& p->z >= player->z - ACTOR_HITBOX_SIZE / 2
		&& p->z <= player->z + ACTOR_HITBOX_SIZE / 2;
}

static uint8_t Projectile_actorHit(Projectile* p)
{
	for(uint8_t n = 0; n < engine.world.activeActorCount; n++)
	{
		uint8_t id = engine.world.activeActorIds[n];
		Actor actor;
		World_readActor(id, &actor);
		if(actor.type != ActorType_Empty && actor.hp > 0)
		{
			if(p->x >= actor.x - ACTOR_HITBOX_SIZE / 2
			&& p->x <= actor.x + ACTOR_HITBOX_SIZE / 2
			&& p->z >= actor.z - ACTOR_HITBOX_SIZE / 2
			&& p->z <= actor.z + ACTOR_HITBOX_SIZE / 2)
			{
				return id;
			}
		}
	}
	return WORLD_NONE_ID;
}

static void Projectile_updateMoving(Projectile* p)
{
	p->x = (int16_t)(p->x + p->dx);
	p->z = (int16_t)(p->z + p->dz);

	if(Map_isBlocked(&engine.map, WORLD_TO_CELL(p->x), WORLD_TO_CELL(p->z)))
	{
		if(p->type == ProjectileType_Rocket || p->type == ProjectileType_MagicOrb || p->type == ProjectileType_Flame)
		{
			Projectile_spawnExplosion(p->x, p->z);
		}
		Projectile_remove(p);
		return;
	}

	if(p->owner == ProjectileOwner_Enemy)
	{
		uint8_t count = (engine.playerCount > 1 && engine.remotePlayerActive) ? 2u : 1u;
		for(uint8_t slot = 0; slot < count; slot++)
		{
			Player* target = Engine_playerForNetworkSlot(slot);
			if(Projectile_hitPlayer(p, target))
			{
				Player_damageFrom(target, p->damage, p->x, p->z);
				Projectile_spawnExplosion(p->x, p->z);
				Projectile_remove(p);
				return;
			}
		}
	}
	else
	{
		uint8_t actorId = Projectile_actorHit(p);
		if(actorId != WORLD_NONE_ID)
		{
			World_damageActorById(actorId, p->damage);
			Projectile_spawnExplosion(p->x, p->z);
			Projectile_remove(p);
			return;
		}
	}
}

void Projectile_initAll(void)
{
	memset(Projectiles, 0, sizeof(Projectiles));
}

void Projectile_updateAll(void)
{
	for(uint8_t i = 0; i < WOLF3D_MAX_PROJECTILES; i++)
	{
		Projectile* p = &Projectiles[i];
		if(p->type == ProjectileType_None)
		{
			continue;
		}

		if(p->life != 0)
		{
			p->life--;
		}
		if(p->life == 0)
		{
			Projectile_remove(p);
			continue;
		}

		if(p->type == ProjectileType_Explosion)
		{
			p->frame++;
			continue;
		}

		Projectile_updateMoving(p);
		p->frame++;
	}
}

void Projectile_drawAll(Renderer* renderer)
{
	for(uint8_t i = 0; i < WOLF3D_MAX_PROJECTILES; i++)
	{
		Projectile* p = &Projectiles[i];
		uint8_t frame;
		uint8_t scaleDiv = WOLF3D_PROJECTILE_SCALE_DIV;

		if(p->type == ProjectileType_None)
		{
			continue;
		}

		switch(p->type)
		{
		case ProjectileType_Explosion:
			frame = (p->frame >> 2);
			if(frame > 2)
			{
				frame = 2;
			}
			frame = (uint8_t)(Data_projectileFrame_Explosion0 + frame);
			scaleDiv = WOLF3D_EXPLOSION_SCALE_DIV;
			break;
		case ProjectileType_Flame:
		case ProjectileType_MagicOrb:
			frame = (p->frame & 2) ? Data_projectileFrame_Flame1 : Data_projectileFrame_Flame0;
			scaleDiv = WOLF3D_FLAME_SCALE_DIV;
			break;
		case ProjectileType_Syringe:
			frame = Data_projectileFrame_Syringe;
			break;
		case ProjectileType_Rocket:
		default:
			frame = Data_projectileFrame_Rocket;
			break;
		}
		Renderer_queueSpriteSpiScaled(renderer, &Data_projectileSprite_frames[frame], WOLF_SPI_BANK_RESOURCE, WOLF_SPI_PROJECTILES_ADDR, p->x, p->z, scaleDiv);
	}
}

void Projectile_spawnToward(uint8_t type, uint8_t owner, int16_t x, int16_t z, int16_t targetX, int16_t targetZ, uint8_t damage)
{
	int16_t vx = (int16_t)(targetX - x);
	int16_t vz = (int16_t)(targetZ - z);
	int16_t denom = max(mabs(vx), mabs(vz));
	uint8_t speed = Projectile_speedForType(type);

	if(denom == 0)
	{
		denom = 1;
	}

	for(uint8_t i = 0; i < WOLF3D_MAX_PROJECTILES; i++)
	{
		if(Projectiles[i].type == ProjectileType_None)
		{
			Projectiles[i].x = x;
			Projectiles[i].z = z;
			Projectiles[i].dx = (int8_t)((vx * speed) / denom);
			Projectiles[i].dz = (int8_t)((vz * speed) / denom);
			Projectiles[i].type = type;
			Projectiles[i].owner = owner;
			Projectiles[i].life = Projectile_lifeForType(type);
			Projectiles[i].frame = 0;
			Projectiles[i].damage = damage;
			if(Projectiles[i].dx == 0 && Projectiles[i].dz == 0)
			{
				Projectiles[i].dz = speed;
			}
			return;
		}
	}
}

void Projectile_spawnAngle(uint8_t type, uint8_t owner, int16_t x, int16_t z, angle_t direction, uint8_t damage)
{
	uint8_t speed = Projectile_speedForType(type);
	int16_t dx = (int16_t)((FixedMath_Cos(direction) * speed) >> FIXED_SHIFT);
	int16_t dz = (int16_t)((FixedMath_Sin(direction) * speed) >> FIXED_SHIFT);

	if(dx == 0 && dz == 0)
	{
		dz = speed;
	}

	for(uint8_t i = 0; i < WOLF3D_MAX_PROJECTILES; i++)
	{
		if(Projectiles[i].type == ProjectileType_None)
		{
			Projectiles[i].x = x;
			Projectiles[i].z = z;
			Projectiles[i].dx = (int8_t)dx;
			Projectiles[i].dz = (int8_t)dz;
			Projectiles[i].type = type;
			Projectiles[i].owner = owner;
			Projectiles[i].life = Projectile_lifeForType(type);
			Projectiles[i].frame = 0;
			Projectiles[i].damage = damage;
			return;
		}
	}
}
