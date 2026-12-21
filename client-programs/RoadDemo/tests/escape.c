/* Can a car always get back to the road? The car physics(../car.c) compiled
	 for this computer: a car is put at every place on the grass, at several
	 headings and speeds, and driven with the throttle down for 10 s(600 steps)
	 -straight, and steering back toward the road as a person would. Lists
	 where it is still within 3 segments of where it started, or never made the road.
	 cc -I tests/native -o /tmp/escape tests/escape.c && /tmp/escape */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16; typedef uint32_t u32; typedef int32_t s32;
#include <avr/pgmspace.h>
#include "../car.h"
#include "road_part.inc"	//the track tables and road_*() out of RoadDemo.c(escape.sh)
#include "../car.c"

/* online.py's driver: the racing line, by presses 8 steps late */
static u8 robot(Car *c, int f, u8 *q){
	if(f % 4 == 0){
		int h = (s8)(c->heading - c->slip), sg = ((c->y + c->speed / 4) >> 3) % TRACK_LEN, lk = (sg + 4) % TRACK_LEN;
		double x = c->x - (int)(sin(h * M_PI / 128) * c->speed / 4);
		double aim = atan2(-(512 - (s8)ai_line[lk][0] - x), 32) * 128 / M_PI + (s8)(road_head[lk] - road_head[sg]) / 2.0, e = aim - h;
		int top = (u8)ai_line[lk][1]; if(top > 52) top = 52;
		q[0] = q[1]; q[1] = q[2];
		q[2] = c->speed < top * .85 ? IN_THROTTLE : 0;
		if(fabs(e) > 12 || (fabs(e) > 4 && f / 4 % 3 == 0)) q[2] |= e > 0 ? IN_RIGHT : IN_LEFT;
	}
	return q[0];
}

static int run(int seg, int left, int out, int h, int v, int policy, int show, int *hits){
	Car c; int road = 0; u8 q[3] = {4, 4, 4};
	int hw = road_half(seg);
	car_init(&c, XC + (left ? hw + out : -(hw + out)), seg*8 + 2);
	c.heading = h; c.speed = v; c.lap = 1; obj_hits = 0;
	int p0 = c.y, far = 0;
	for(int f=0; f<600; f++){
		u8 in = IN_THROTTLE;
		int want = c.x > XC ? 24 : -24;	//about 34 degrees back toward the road
		int e = want - (s8)c.heading;
		if(policy == 1 && !road) in |= e > 3 ? IN_RIGHT : e < -3 ? IN_LEFT : 0;
		if(policy == 2) in = robot(&c, f, q);
		car_update(&c, in, f);
		int d = c.x > XC ? c.x - XC : XC - c.x;
		if(d <= road_half(c.y >> 3)) road = 1;
		int p = track_dy(c.y, p0); if(p > far) far = p;
		if(show && f % show == 0) printf("  %3d seg %d out %d h %d v %d recoil %d hits %d\n", f, c.y >> 3, d - road_half(c.y >> 3), (s8)c.heading, c.speed, c.recoil_mag, obj_hits);
		if(road && far > 24) return 0;
	}
	*hits = obj_hits;
	return far <= 24 ? 2 : 1;
}
int main(int n, char **a){
	if(n > 6){ int k; printf("%d\n", run(atoi(a[1]), atoi(a[2]), atoi(a[3]), atoi(a[4]), atoi(a[5]), atoi(a[6]), 20, &k)); return 0; }
	static const int hs[] = {0, 16, 40, -16, -40, 64, -64, 100, -100, 127}, vs[] = {0, 20, 50};
	for(int policy=0; policy<3; policy++){
		int bad = 0, off = 0, all = 0, shown = 0;
		for(int s=0; s<TRACK_LEN; s++) for(int l=0; l<2; l++){
			int b = 0, ex[4] = {0};
			for(int o=4; o<20; o++) for(int i=0; i<10; i++) for(int j=0; j<3; j++){
				int k = 0, r = run(s, l, o, hs[i] & 255, vs[j], policy, 0, &k); all++;
				if(r == 2){ if(!b++){ ex[0] = o; ex[1] = hs[i]; ex[2] = vs[j]; ex[3] = k; } bad++; }
				else if(r == 1) off++;
			}
			if(b && shown++ < 40) printf("%s seg %d %s: %d of 480 stuck, e.g. out %d heading %d speed %d(%d hits)\n", policy == 2 ? "robot" : policy ? "steering" : "straight", s, l ? "left" : "right", b, ex[0], ex[1], ex[2], ex[3]);
		}
		printf("%s: %d stuck, %d never on the road but moving, of %d\n", policy == 2 ? "robot" : policy ? "steering back" : "throttle only", bad, off, all);
	}
}
