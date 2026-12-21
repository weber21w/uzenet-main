#ifndef PARTICLE_H
#define PARTICLE_H

#include "Defines.h"
#include "Draw.h"

typedef struct Particle
{
	int8_t x;
	int8_t y;
	int8_t velX;
	int8_t velY;
}Particle;

struct ParticleSystem
{
	int16_t worldX;
	int16_t worldY;
	uint8_t life;
	Particle particles[PARTICLES_PER_SYSTEM];
};

typedef struct ParticleSystem ParticleSystem;

#define PARTICLE_SYSTEM_GRAVITY 3
#ifndef PARTICLE_SYSTEM_MANAGER_MAX_SYSTEMS
#define PARTICLE_SYSTEM_MANAGER_MAX_SYSTEMS 4
#endif

extern ParticleSystem ParticleSystemManager_systems[PARTICLE_SYSTEM_MANAGER_MAX_SYSTEMS];

bool Particle_IsActive(const Particle *particle);
bool ParticleSystem_IsActive(const ParticleSystem *system);
void ParticleSystem_Init(ParticleSystem *system);
void ParticleSystem_Step(ParticleSystem *system);
void ParticleSystem_Draw(ParticleSystem *system, int x, int scale);
void ParticleSystem_Explode(ParticleSystem *system);
void ParticleSystemManager_Init(void);
void ParticleSystemManager_Draw(void);
void ParticleSystemManager_Update(void);
void ParticleSystemManager_CreateExplosion(int16_t x, int16_t y, bool isWhite);

#endif