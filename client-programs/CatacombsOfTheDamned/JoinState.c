#include "Game.h"
#include "Map.h"
#include "Projectile.h"
#include "FixedMath.h"

#if WITH_UZENET
extern GameState Game_state;
extern uint16_t Game_simRandomState;

// Transfer logical state directly from its existing storage while frozen.
// Particles, sound, render buffers and explored-map UI are console-local.
typedef struct { uint8_t *data; uint16_t size; } GameJoinSpan;
#define JOIN_SPAN(v) { (uint8_t *)(void *)&(v), sizeof(v) }
static const GameJoinSpan Game_joinSpans[] PROGMEM = {
	JOIN_SPAN(Map_level), JOIN_SPAN(Game_players), JOIN_SPAN(EnemyManager_enemies),
	JOIN_SPAN(ProjectileManager_projectiles), JOIN_SPAN(Game_stats),
	JOIN_SPAN(Game_globalTickFrame), JOIN_SPAN(Game_simRandomState),
	JOIN_SPAN(Game_floor), JOIN_SPAN(Game_state)
};
#undef JOIN_SPAN

#define GAME_JOIN_BYTES ((sizeof(Map_level) + sizeof(Game_players) + sizeof(EnemyManager_enemies) + \
		sizeof(ProjectileManager_projectiles) + sizeof(Game_stats) + \
		sizeof(Game_globalTickFrame) + sizeof(Game_simRandomState) + \
		sizeof(Game_floor) + sizeof(Game_state) + 15U) & ~15U)
typedef char GameJoinFitsEsp[GAME_JOIN_BYTES <= 1536 ? 1 : -1];
uint16_t Game_JoinStateSize(void){
	return GAME_JOIN_BYTES;
}

uint8_t Game_JoinStateByte(uint16_t offset, bool write, uint8_t value){
	for(uint8_t i = 0; i < sizeof(Game_joinSpans)/sizeof(Game_joinSpans[0]); ++i){
		uint16_t size = pgm_read_word(&Game_joinSpans[i].size);
		if(offset < size){
			uint8_t *p = (uint8_t *)(uintptr_t)pgm_read_word(&Game_joinSpans[i].data) + offset;
			if(write) *p = value;
			return *p;
		}
		offset -= size;
	}
	return 0;
}

bool Game_PrepareJoin(void){
	// Find the nearest empty cell, avoiding actors and interactive pickups.
	Player *p = &Game_players[1];
	Player *host = &Game_players[0];
	uint8_t best = 255;
	int16_t spawnX = 0, spawnY = 0;
	for(uint8_t y = 1; y < MAP_HEIGHT - 1; ++y){
		for(uint8_t x = 1; x < MAP_WIDTH - 1; ++x){
			uint8_t distance = ABS((int8_t)x - (int8_t)CELL_FROM_WORLD(host->entity.x)) +
				ABS((int8_t)y - (int8_t)CELL_FROM_WORLD(host->entity.y));
			if(distance >= best || Map_GetCellSafe(x, y) != CELL_EMPTY) continue;
			p->entity.x = WORLD_CELL_CENTER(x); p->entity.y = WORLD_CELL_CENTER(y);
			if(Player_IsWorldColliding(p) || EnemyManager_GetOverlappingEnemyEntity(&p->entity) ||
				Entity_IsOverlappingPoint(&p->entity, host->entity.x, host->entity.y)) continue;
			best = distance; spawnX = p->entity.x; spawnY = p->entity.y;
		}
	}
	if(best == 255) return false;
	Player_Init(p);
	p->entity.x = spawnX; p->entity.y = spawnY; p->angle = host->angle;
	return true;
}

#endif
