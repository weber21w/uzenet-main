#ifndef PROJECTILE_H
#define PROJECTILE_H

#include "Defines.h"
#include "Entity.h"

#define PROJECTILE_PLAYER1_OWNER_ID 0xff
#define PROJECTILE_PLAYER2_OWNER_ID 0xfe
#ifndef PROJECTILE_MANAGER_MAX_PROJECTILES
#define PROJECTILE_MANAGER_MAX_PROJECTILES 3
#endif

typedef struct Projectile{
	Entity entity;
	uint8_t angle;
	uint8_t life;
	uint8_t ownerId;
}Projectile;

extern Projectile ProjectileManager_projectiles[PROJECTILE_MANAGER_MAX_PROJECTILES];

Entity *Projectile_GetOwner(const Projectile *projectile);
uint8_t Projectile_GetLocalPlayerOwnerId(void);
Projectile *ProjectileManager_FireProjectile(Entity *owner, int16_t x, int16_t y, uint8_t angle);
void ProjectileManager_Init(void);
void ProjectileManager_Draw(void);
void ProjectileManager_Update(void);

#endif
