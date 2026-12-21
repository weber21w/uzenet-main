/*
 * Race car physics, ported from RCF1(uzenet-master/client-programs/RCF1:
 * car_physics.c and rcp_contact.c, its default handling): the same speed,
 * steering ramp, powerslide, recoil and wall response, and the same
 * two-body car contact.
 *
 * RCF1 drives on a flat map. Here the world is the road itself: x is across
 * it and y along it, and a car's heading is relative to the road. As a car
 * moves along a corner the road turns under it, so its heading is turned
 * back by as much(car_update): left alone it runs wide, the way a real car
 * would, and the view(always down the road) shows it at that angle.
 *
 * Units are RCF1's: pixels in 8.8, 8 to a unit of the road(a car is 1 unit
 * wide and 1.7 long, the road 6 wide). Heading: 0 = straight down the
 * road, growing clockwise seen from above; 0x40 points to the driver's left
 * (-x is right), exactly RCF1's vector convention.
 */
#pragma once
#include <stdint.h>
#include "data/track.h"

/* Handling: the top speed(RCF1's is 79, a speed unit is about 1/30 px a
	 frame) and how many times faster than RCF1's a slide dies away */
#ifndef CAR_TOP
#define CAR_TOP		64u
#endif
#ifndef SLIP_GRIP
#define SLIP_GRIP	6u
#endif
/* Not RCF1's: with neither Left nor Right held the car turns back to face
	 down the road, CENTER/256 of a heading unit a frame for each unit of
	 speed(1.25 units a frame at 64), as in most racers seen from behind. And a
	 slide is held to speed >> SLIP_SHIFT(RCF1: 1) */
#ifndef CENTER
#define CENTER		5u
#endif
#ifndef SLIP_SHIFT
#define SLIP_SHIFT	2u
#endif

#define TRACK_PX	((uint16_t)TRACK_LEN*8)	//pixels a lap
#define XC		512u			//x of the road's centre
#define ROAD_HALF	24	//px: the road's usual half width(road_half() gives it per segment),
#define KERB_W		4	//then KERB_W of kerb,
#define GRASS_W		16	//GRASS_W of grass(signs and bushes on it), and a barrier just before the trees

#define SURF_ROAD	0u
#define SURF_KERB	1u
#define SURF_GRASS	2u
#define SURF_WALL	3u

#define IN_LEFT		0x01u
#define IN_RIGHT	0x02u
#define IN_THROTTLE	0x04u
#define IN_GEAR_UP	0x08u	//one frame each: change gear(manual gearbox only)
#define IN_GEAR_DOWN	0x10u

/* A car's setup: levels 0..LEVEL_MAX of grip, acceleration and top speed.
	 LEVEL_MID all round is the car the computer drives */
#define LEVEL_MAX	4u
#define LEVEL_MID	2u
#define DRAFT_MAX	6u	//speed units a slipstream adds to the top speed
#define DMG_MAX		3u	//crashes that count,
#define DMG_STEP	2u	//and the speed units each takes off the top speed
#define SHIFT_BURST	15u	//a perfect shift's burst: 0.5 s
#define CAR_KEEP	3u

typedef struct {
	uint8_t x_frac, y_frac;
	uint16_t x, y;		//centre: x across(XC = the middle), y along the lap
	uint8_t heading;	//relative to the road
	uint8_t speed_frac, speed;
	uint8_t slip_frac;
	int8_t slip;		//direction of travel = heading - slip
	int8_t kick;
	uint8_t recoil_mag, recoil_angle;
	uint8_t steer_phase, prev_phase;
	uint8_t turn_frac;	//the heading below one unit, as it turns back straight
	uint8_t surf_left:2, surf_right:2, contact:1, hard_hit:1, skid:1, done:1;
	int8_t vx, vy;		//last frame's motion(RCF1 vector units), for contact
	uint8_t lap;		//start line crossings: 1 on the first lap
	/* CAR_KEEP bytes that a car put back on the road keeps(ai.c) */
	uint8_t grip:3, accel:3, manual:1, :1;	//the setup(car_init: LEVEL_MID, automatic)
	uint8_t top:3, gear:2, draft:3;	//gear 0-3: manual gearbox only. draft: how much slipstream it has(sim_frame)
	uint8_t burst:5, spin:1, dmg:2;	//burst: 2 frames each of extra pull(a perfect shift or launch), or of wheelspin(spin). dmg: hard crashes, each DMG_STEP off the top speed
} Car;

void car_init(Car *c, uint16_t x, uint16_t y);
/* One 60 Hz update with pad-style input(IN_*); frame = frame counter.
	 Returns how far the road turned under the car, 1/65536 turns */
int16_t car_update(Car *c, uint8_t input, uint8_t frame);
/* Collide every pair; returns the hardest closing speed of car mine's
	 contacts(0: none) */
uint8_t cars_collide(Car *cars, uint8_t n, uint8_t mine);
/* A unit vector(|v| = 127) for a heading, and back */
void car_polar(uint8_t angle, int8_t *dx, int8_t *dy);
uint8_t car_atan2(int16_t dx, int16_t dy);
/* The road at segment seg(RoadDemo.c): its turn(1/128 radians a segment)
	 and pitch(1/4096 units of rise a unit) */
uint8_t road_half(uint8_t seg);
/* The solid roadside object(a sign's post, a bush) at the start of segment
	 seg, left(+x) or right: its middle's distance from the road's middle, px
	 (0: none), and its half width at *half */
uint8_t road_obj(uint8_t seg, uint8_t left, uint8_t *half);	//px
int8_t road_turn(uint8_t seg);
int16_t road_pitch(uint8_t seg);
/* Race distance: laps and pixels */
static inline int16_t car_progress(const Car *c){ return (int16_t)c->lap * (int16_t)TRACK_PX + (int16_t)c->y; }
/* y2 - y1 the short way round the lap */
static inline int16_t track_dy(uint16_t y2, uint16_t y1){
	int16_t d = (int16_t)(y2 - y1);
	if(d > (int16_t)(TRACK_PX/2)) d -= TRACK_PX;
	if(d < -(int16_t)(TRACK_PX/2)) d += TRACK_PX;
	return d;
}
