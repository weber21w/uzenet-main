/* Opponent drivers(ai.c) */
#pragma once
#include <stdint.h>
#include "car.h"

typedef struct {
	uint8_t pers:2, input:3;	//personality, held pad input
	uint8_t think:4, press_at:4;	//frames left in this steering window, where its press starts
	uint8_t press_n:4;		//frames pressed this window
	int8_t dir:2, last_dir:2;	//-1 left, +1 right
	uint8_t idle;			//frames since steering was last held
	int8_t offset, goal;		//across the line(px, + = left) and where it is drifting
	uint8_t timer, mistake, stuck, last_seg;
} Ai;

void ai_seed(uint16_t seed);
/* The drivers' own setups(RoadDemo.c's car_setup), by personality: all
	 round with grip, a straight-line car, a quick starter */
#define SETUP(g, a, t)	((g) | (a) << 3 | (t) << 6)
extern const uint16_t ai_setup[3];
void ai_init(Ai *ai, uint8_t personality);
/* This frame's pad input(IN_*) for cars[self]; player_value is the
	 player's car_progress(), for a mild rubber band */
uint8_t ai_drive(Ai *ai, Car *cars, uint8_t self, uint8_t ncars, int16_t player_value);
