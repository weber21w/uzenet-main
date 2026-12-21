#include "Particle.h"
#include "FixedMath.h"
#include "Screen.h"
#include "Game.h"

ParticleSystem ParticleSystemManager_systems[PARTICLE_SYSTEM_MANAGER_MAX_SYSTEMS];

#define PARTICLE_SYSTEM_LIFE_MASK 0x7f
#define PARTICLE_SYSTEM_WHITE_FLAG 0x80

static uint8_t ParticleSystem_GetLife(const ParticleSystem *system){
	return system->life & PARTICLE_SYSTEM_LIFE_MASK;
}

static void ParticleSystem_SetLife(ParticleSystem *system, uint8_t life){
	system->life = (uint8_t)((system->life & PARTICLE_SYSTEM_WHITE_FLAG) | (life & PARTICLE_SYSTEM_LIFE_MASK));
}

static bool ParticleSystem_IsWhite(const ParticleSystem *system){
	return (system->life & PARTICLE_SYSTEM_WHITE_FLAG) != 0;
}

static void ParticleSystem_SetWhite(ParticleSystem *system, bool isWhite){
	if(isWhite)
		system->life |= PARTICLE_SYSTEM_WHITE_FLAG;
	else
		system->life &= (uint8_t)~PARTICLE_SYSTEM_WHITE_FLAG;
}

bool Particle_IsActive(const Particle *particle){
	return particle->x != -128;
}

bool ParticleSystem_IsActive(const ParticleSystem *system){
	return ParticleSystem_GetLife(system) > 0;
}

void ParticleSystem_Init(ParticleSystem *system){
	system->life = 0;
}

void ParticleSystem_Step(ParticleSystem *system){
	uint8_t i;
	for(i = 0; i < PARTICLES_PER_SYSTEM; i++){
		Particle *p = &system->particles[i];
		if(Particle_IsActive(p)){
			p->velY += PARTICLE_SYSTEM_GRAVITY;

			if(p->x + p->velX < -127 || p->x + p->velX > 127 || p->y + p->velY < -127){
				p->x = -128;
				continue;
			}

			if(p->y + p->velY >= 128){
				p->velY = p->velX = 0;
				p->y = 127;
			}

			p->x += p->velX;
			p->y += p->velY;
		}
	}
	ParticleSystem_SetLife(system, ParticleSystem_GetLife(system) - 1);
}

void ParticleSystem_Draw(ParticleSystem *system, int x, int halfScale){
	int scale = 2 * halfScale;
	int8_t horizon = Renderer_GetHorizon(x);
	uint8_t colour = ParticleSystem_IsWhite(system) ? COLOUR_WHITE : COLOUR_BLACK;
	uint8_t i;

	for(i = 0; i < PARTICLES_PER_SYSTEM; i++){
		Particle *p = &system->particles[i];
		if(Particle_IsActive(p)){
			int outX = x + ((p->x * scale) >> 8);
			int outY = horizon + ((p->y * scale) >> 8);
			if(outX >= 0 && outY >= 0 && outX < DISPLAY_WIDTH - 1 && outY < DISPLAY_HEIGHT - 1 && halfScale >= Renderer_wBuffer[outX]){
				Screen_PutPixel(outX, outY, colour);
				Screen_PutPixel(outX + 1, outY, colour);
				Screen_PutPixel(outX + 1, outY + 1, colour);
				Screen_PutPixel(outX, outY + 1, colour);
			}
		}
	}
}

void ParticleSystem_Explode(ParticleSystem *system){
	uint8_t i;
	for(i = 0; i < PARTICLES_PER_SYSTEM; i++){
		Particle *p = &system->particles[i];
		p->x = (Game_GetVisualRandom() & 31) - 16;
		p->y = (Game_GetVisualRandom() & 31) - 16;
		p->velX = (Game_GetVisualRandom() & 31) - 16;
		p->velY = (Game_GetVisualRandom() & 31) - 25;
	}
	ParticleSystem_SetLife(system, 22);
}

void ParticleSystemManager_Draw(void){
	uint8_t i;
	for(i = 0; i < PARTICLE_SYSTEM_MANAGER_MAX_SYSTEMS; i++){
		ParticleSystem *system = &ParticleSystemManager_systems[i];
		if(ParticleSystem_IsActive(system)){
			int16_t screenX;
			int16_t screenW;
			if(Renderer_TransformAndCull(system->worldX, system->worldY, &screenX, &screenW)){
				QueuedDrawable *drawable = Renderer_CreateQueuedDrawable((uint8_t)screenW);
				if(drawable){
					drawable->flags = QUEUED_DRAWABLE_MAKE_FLAGS(DRAWABLE_PARTICLE_SYSTEM, false);
					drawable->x = (int8_t)screenX;
					drawable->inverseCameraDistance = (uint8_t)screenW;
					drawable->particleSystem = system;
				}
			}
		}
	}
}

void ParticleSystemManager_Init(void){
	uint8_t i;
	for(i = 0; i < PARTICLE_SYSTEM_MANAGER_MAX_SYSTEMS; i++)
		ParticleSystem_Init(&ParticleSystemManager_systems[i]);
}

void ParticleSystemManager_Update(void){
	uint8_t i;
	for(i = 0; i < PARTICLE_SYSTEM_MANAGER_MAX_SYSTEMS; i++){
		if(ParticleSystem_IsActive(&ParticleSystemManager_systems[i]))
			ParticleSystem_Step(&ParticleSystemManager_systems[i]);
	}
}

void ParticleSystemManager_CreateExplosion(int16_t worldX, int16_t worldY, bool isWhite){
	ParticleSystem *newSystem = NULL;
	uint8_t n;
	for(n = 0; n < PARTICLE_SYSTEM_MANAGER_MAX_SYSTEMS; n++){
		if(!ParticleSystem_IsActive(&ParticleSystemManager_systems[n])){
			newSystem = &ParticleSystemManager_systems[n];
			break;
		}
	}

	if(!newSystem){
		newSystem = &ParticleSystemManager_systems[0];
		for(n = 1; n < PARTICLE_SYSTEM_MANAGER_MAX_SYSTEMS; n++){
			if(ParticleSystem_GetLife(&ParticleSystemManager_systems[n]) < ParticleSystem_GetLife(newSystem))
				newSystem = &ParticleSystemManager_systems[n];
		}
	}

	newSystem->worldX = worldX;
	newSystem->worldY = worldY;
	ParticleSystem_SetWhite(newSystem, isWhite);
	ParticleSystem_Explode(newSystem);
}