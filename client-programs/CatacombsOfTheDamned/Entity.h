#ifndef ENTITY_H
#define ENTITY_H

#include "Defines.h"

#define ENTITY_SIZE 192

typedef struct Entity{
	int16_t x;
	int16_t y;
}Entity;

bool Entity_IsOverlappingEntity(const Entity *entity, const Entity *other);
bool Entity_IsOverlappingPoint(const Entity *entity, int16_t pointX, int16_t pointY);

#endif
