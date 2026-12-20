#ifndef PROJECTILE_H_
#define PROJECTILE_H_

#include "Defines.h"
#include "FixedMath.h"
#include "Renderer.h"

#ifndef WOLF3D_MAX_PROJECTILES
#define WOLF3D_MAX_PROJECTILES 8
#endif

#ifndef WOLF3D_ENABLE_PROJECTILES
#define WOLF3D_ENABLE_PROJECTILES 1
#endif

#ifndef WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS
#define WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS 1
#endif

enum ProjectileType
{
	ProjectileType_None,
	ProjectileType_Rocket,
	ProjectileType_Explosion,
	ProjectileType_Flame,
	ProjectileType_Syringe,
	ProjectileType_MagicOrb
};

enum ProjectileOwner
{
	ProjectileOwner_Player,
	ProjectileOwner_Enemy
};

typedef struct Projectile
{
	int16_t x;
	int16_t z;
	int8_t dx;
	int8_t dz;
	uint8_t type;
	uint8_t owner;
	uint8_t life;
	uint8_t frame;
	uint8_t damage;
} Projectile;

void Projectile_initAll(void);
void Projectile_updateAll(void);
void Projectile_drawAll(Renderer* renderer);
void Projectile_spawnToward(uint8_t type, uint8_t owner, int16_t x, int16_t z, int16_t targetX, int16_t targetZ, uint8_t damage);
void Projectile_spawnAngle(uint8_t type, uint8_t owner, int16_t x, int16_t z, angle_t direction, uint8_t damage);

#endif
