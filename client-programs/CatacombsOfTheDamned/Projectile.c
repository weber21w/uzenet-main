#include "Defines.h"
#include "Projectile.h"
#include "Map.h"
#include "FixedMath.h"
#include "Particle.h"
#include "Enemy.h"
#include "Game.h"
#include "Player.h"
#include "Generated/SpriteTypes.h"
#include "Screen.h"
#include "Sounds.h"

Projectile ProjectileManager_projectiles[PROJECTILE_MANAGER_MAX_PROJECTILES];

uint8_t Projectile_GetLocalPlayerOwnerId(void){
	return Game_localPlayerId ? PROJECTILE_PLAYER2_OWNER_ID : PROJECTILE_PLAYER1_OWNER_ID;
}

Projectile *ProjectileManager_FireProjectile(Entity *owner, int16_t x, int16_t y, uint8_t angle){
	uint8_t i;
	for(i = 0; i < PROJECTILE_MANAGER_MAX_PROJECTILES; i++){
		Projectile *p = &ProjectileManager_projectiles[i];
		if(p->life == 0){
			if(owner == &Game_players[0].entity)
				p->ownerId = PROJECTILE_PLAYER1_OWNER_ID;
			else if(owner == &Game_players[1].entity)
				p->ownerId = PROJECTILE_PLAYER2_OWNER_ID;
			else{
				uint8_t n;
				p->ownerId = 0;
				for(n = 0; n < ENEMY_MANAGER_MAX_ENEMIES; n++){
					if(&EnemyManager_enemies[n].entity == owner)
					{
						p->ownerId = n;
						break;
					}
				}
			}

			p->life = 255;
			p->entity.x = x;
			p->entity.y = y;
			p->angle = angle;
			return p;
		}
	}
	return NULL;
}

Entity *Projectile_GetOwner(const Projectile *projectile){
	if(projectile->ownerId == PROJECTILE_PLAYER1_OWNER_ID)
		return &Game_players[0].entity;
	if(projectile->ownerId == PROJECTILE_PLAYER2_OWNER_ID)
		return &Game_players[1].entity;
	return &EnemyManager_enemies[projectile->ownerId].entity;
}

void ProjectileManager_Update(void){
	uint8_t i;
	for(i = 0; i < PROJECTILE_MANAGER_MAX_PROJECTILES; i++){
		Projectile *p = &ProjectileManager_projectiles[i];
		if(p->life > 0){
			int16_t deltaX;
			int16_t deltaY;
			bool hitAnything = false;
			Entity *owner;

			p->life--;
			deltaX = FixedCos(p->angle) / 4;
			deltaY = FixedSin(p->angle) / 4;
			p->entity.x += deltaX;
			p->entity.y += deltaY;
			owner = Projectile_GetOwner(p);

			if(Map_IsBlockedAtWorldPosition(p->entity.x, p->entity.y)){
				uint8_t cellX = CELL_FROM_WORLD(p->entity.x);
				uint8_t cellY = CELL_FROM_WORLD(p->entity.y);

				if(Map_GetCellSafe(cellX, cellY) == CELL_URN){
					Map_SetCell(cellX, cellY, CELL_EMPTY);
					ParticleSystemManager_CreateExplosion(WORLD_CELL_CENTER(cellX), WORLD_CELL_CENTER(cellY), true);

					switch(Game_GetRandom() % 5){
					case 0:
						EnemyManager_Spawn(ENEMY_SPIDER, WORLD_CELL_CENTER(cellX), WORLD_CELL_CENTER(cellY));
						break;
					case 1:
						Map_SetCell(cellX, cellY, CELL_POTION);
						break;
					case 2:
						Map_SetCell(cellX, cellY, CELL_COINS);
						break;
					}
					Sound_PlayAt(Sounds_Kill, p->entity.x, p->entity.y);
				}else
					Sound_PlayAt(Sounds_Hit, p->entity.x, p->entity.y);
				hitAnything = true;
			}
			else
		{
				uint8_t damageAmount = 0;
				EnemyType ownerType = ENEMY_PLAYER;

				if(owner == &Game_players[0].entity || owner == &Game_players[1].entity){
					Enemy *overlappingEnemy;
					damageAmount = PLAYER_ATTACK_STRENGTH;
					overlappingEnemy = EnemyManager_GetOverlappingEnemyPoint(p->entity.x, p->entity.y);
					if(overlappingEnemy){
						Enemy_Damage(overlappingEnemy, owner, damageAmount);
						hitAnything = true;
					}
				}
				else{
					Enemy *ownerEnemy = (Enemy *)owner;
					const EnemyArchetype *enemyArchetype = Enemy_GetArchetype(ownerEnemy);
					ownerType = Enemy_GetType(ownerEnemy);
					if(enemyArchetype)
						damageAmount = EnemyArchetype_GetAttackStrength(enemyArchetype);
				}

				if(!hitAnything){
					uint8_t n;
					for(n = 0; n < 2; n++){
						Player *player;
						if(!Game_PlayerIsActive(n))
							continue;
						player = &Game_players[n];
						if(owner != &player->entity && Entity_IsOverlappingPoint(&player->entity, p->entity.x, p->entity.y)){
							Player_Damage(player, damageAmount);
							if(player->hp == 0)
								Game_stats.killedBy = ownerType;
							hitAnything = true;
							break;
						}
					}
				}
			}

			if(hitAnything){
				ParticleSystemManager_CreateExplosion(p->entity.x - deltaX, p->entity.y - deltaY, false);
				p->life = 0;
			}
		}
	}
}

void ProjectileManager_Init(void){
	uint8_t i;
	for(i = 0; i < PROJECTILE_MANAGER_MAX_PROJECTILES; i++)
		ProjectileManager_projectiles[i].life = 0;
}

void ProjectileManager_Draw(void){
	uint8_t i;
	for(i = 0; i < PROJECTILE_MANAGER_MAX_PROJECTILES; i++){
		Projectile *p = &ProjectileManager_projectiles[i];
		if(p->life > 0){
			Renderer_DrawObject(p->ownerId == Projectile_GetLocalPlayerOwnerId() ? projectileSpriteData : enemyProjectileSpriteData,
				p->entity.x, p->entity.y, 32, ANCHOR_BELOW_CENTER, false);
		}
	}
}