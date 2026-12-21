#include "Entity.h"

bool Entity_IsOverlappingEntity(const Entity *entity, const Entity *other){
	return (entity->x >= other->x - ENTITY_SIZE && entity->x <= other->x + ENTITY_SIZE
		&& entity->y >= other->y - ENTITY_SIZE && entity->y <= other->y + ENTITY_SIZE);
}

bool Entity_IsOverlappingPoint(const Entity *entity, int16_t pointX, int16_t pointY){
	return (pointX >= entity->x - ENTITY_SIZE / 2 && pointX <= entity->x + ENTITY_SIZE / 2
		&& pointY >= entity->y - ENTITY_SIZE / 2 && pointY <= entity->y + ENTITY_SIZE / 2);
}
