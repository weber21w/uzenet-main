/* What each car setup and gearbox is worth: the car physics(../car.c)
	 compiled for this computer(setups.sh), a car alone driven along the racing
	 line by race.py's steering, 6 laps. Prints the time to three speeds from
	 rest, and the mean lap */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16; typedef uint32_t u32; typedef int32_t s32;
#include <avr/pgmspace.h>
#include "../car.h"
#include "road_part.inc"
#include "../car.c"
static int shift_at[3] = {24, 42, 61};
/* fast: how far over the line's corner speeds it dares */
static double laps(int g, int a, int t, int manual, int fast, int *t30, int *t50, int *t60, int *offroad){
	Car c; car_init(&c, XC, 8); c.lap = 1; c.grip = g; c.accel = a; c.top = t; c.manual = manual;
	int f = 0; *t30 = *t50 = *t60 = *offroad = 0;
	u8 in = 0;
	for(; f<60000 && c.lap < 7; f++){
		if(f % 4 == 0){
			int sg = c.y >> 3, lk = (sg + 3) % TRACK_LEN, dh = (s8)(road_head[lk] - road_head[sg]);
			double aim = atan2(-((512 - (s8)ai_line[lk][0]) - c.x), 24) * 128 / M_PI + dh / 2.0, e = aim - (s8)(c.heading - c.slip);
			in = c.speed < (u8)ai_line[lk][1] + fast ? IN_THROTTLE : 0;
			if(e > 3) in |= IN_RIGHT; else if(e < -3) in |= IN_LEFT;
		}
		u8 i2 = in;
		if(manual && f % 6 == 0){
			if(c.gear < 3 && c.speed >= shift_at[c.gear]) i2 |= IN_GEAR_UP;
			else if(c.gear && c.speed < shift_at[c.gear-1] - 6) i2 |= IN_GEAR_DOWN;
		}
		car_update(&c, i2, f);
		if(!*t30 && c.speed >= 30) *t30 = f;
		if(!*t50 && c.speed >= 50) *t50 = f;
		if(!*t60 && c.speed >= 60) *t60 = f;
		*offroad += (c.surf_left == SURF_GRASS) || (c.surf_right == SURF_GRASS);
	}
	return f / 6.0 / 60;
}
int main(){
	static const u8 s[][3] = {{2,2,2},{4,2,0},{4,0,2},{2,4,0},{0,4,2},{0,2,4},{2,0,4},{3,3,0},{0,3,3},{3,0,3},{1,2,3},{2,1,3},{2,3,1},{3,2,1},{3,1,2},{1,3,2}};
	for(int fast=4; fast<=12; fast+=4) for(unsigned i=0; i<sizeof s/3; i++){
		printf("+%-2d grip %d accel %d speed %d ", fast, s[i][0], s[i][1], s[i][2]);
		for(int m=0; m<2; m++){
			int a, b, c, o; double l = laps(s[i][0], s[i][1], s[i][2], m, fast, &a, &b, &c, &o);
			printf(" | %s 30/50/60 in %.1f %.1f %.1f s lap %.2f grass %4d", m ? "manual" : "auto", a/60., b/60., c/60., l, o);
		}
		printf("\n");
	}
}
