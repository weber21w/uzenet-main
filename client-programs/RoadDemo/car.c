/* Race car physics and contact: see car.h. The arithmetic of every step is
	 RCF1's(car_physics.c, rcp_contact.c); what differs is said where it does. */
#include <string.h>
#include <avr/pgmspace.h>
#include "car.h"

/* RCF1's vector table: row = magnitude(speed*2 & 0xF0), column = 16 angle
	 phases inside a quadrant */
static const uint8_t vec_tab[256] PROGMEM = {
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x01,0x02,0x03,0x04,0x05,0x05,0x06,0x06,0x07,0x07,0x08,0x08,0x08,0x08,
	0x00,0x01,0x03,0x05,0x06,0x08,0x0A,0x0B,0x0C,0x0D,0x0E,0x0F,0x10,0x10,0x10,0x11,
	0x00,0x02,0x05,0x07,0x0A,0x0C,0x0F,0x11,0x13,0x14,0x16,0x17,0x18,0x19,0x19,0x19,
	0x00,0x03,0x07,0x0A,0x0D,0x11,0x14,0x16,0x19,0x1B,0x1D,0x1F,0x20,0x21,0x21,0x22,
	0x00,0x04,0x08,0x0D,0x11,0x15,0x19,0x1C,0x1F,0x22,0x24,0x26,0x28,0x29,0x2A,0x2A,
	0x00,0x05,0x0A,0x0F,0x14,0x19,0x1E,0x22,0x26,0x29,0x2C,0x2E,0x30,0x32,0x32,0x33,
	0x00,0x06,0x0C,0x12,0x18,0x1D,0x23,0x27,0x2C,0x30,0x33,0x36,0x38,0x3A,0x3B,0x3B,
	0x00,0x07,0x0E,0x15,0x1B,0x22,0x28,0x2D,0x32,0x37,0x3B,0x3E,0x40,0x42,0x43,0x44,
	0x00,0x08,0x0F,0x17,0x1F,0x26,0x2D,0x33,0x39,0x3E,0x42,0x46,0x49,0x4B,0x4C,0x4C,
	0x00,0x08,0x11,0x1A,0x22,0x2A,0x32,0x39,0x3F,0x45,0x49,0x4D,0x51,0x53,0x54,0x55,
	0x00,0x09,0x13,0x1D,0x26,0x2E,0x37,0x3E,0x45,0x4B,0x51,0x55,0x59,0x5B,0x5D,0x5D,
	0x00,0x0A,0x15,0x1F,0x29,0x33,0x3C,0x44,0x4E,0x52,0x58,0x60,0x61,0x64,0x65,0x66,
	0x00,0x0B,0x17,0x22,0x2D,0x37,0x41,0x4A,0x52,0x59,0x60,0x65,0x69,0x6C,0x6E,0x6E,
	0x00,0x0C,0x18,0x24,0x30,0x3B,0x46,0x4F,0x58,0x60,0x67,0x6D,0x71,0x74,0x76,0x77,
	0x00,0x0D,0x1A,0x27,0x34,0x3F,0x4B,0x55,0x5F,0x67,0x6E,0x74,0x79,0x7D,0x7F,0x7F,
};

/* Every car has RCF1's class 0 car with engine, acceleration and tyres at
	 level 2 of 4, but slower(RCF1: a target speed of 79) and with more grip
	 (car.h): seen from behind, RCF1's long slides were too hard to hold */
#define TARGET(c)	((uint8_t)(CAR_TOP + ((((c)->top + (c)->manual) * TOP_STEP) >> 1) - ((LEVEL_MID * TOP_STEP) >> 1) + (c)->draft - (c)->dmg * DMG_STEP))
#define ACCEL_COEF(c)	((uint8_t)(0x50u - LEVEL_MID * ACCEL_STEP + ((c)->accel + (c)->manual) * ACCEL_STEP))	//RCF1's gentler table: 0x50 at level 2
#define TIRE_COEF	0x80u
/* What a level is worth, tuned with tests/setups.sh so that no way to spend
	 the points is much the best: half speed units, 1/256 of the speed still
	 to gain * 16, and the speed the tyres scrub off in a corner(1/4096 a
	 frame for each 1/128 of turn, for each level short of the most) */
#ifndef TOP_STEP
#define TOP_STEP	2
#endif
#ifndef ACCEL_STEP
#define ACCEL_STEP	16
#endif
#ifndef SCRUB
#define SCRUB		10
#endif
#define TIRE_GRIP(c)	(12u + (c)->grip)	//RCF1: base grip 12/16, +1/16 a tyre level

/* The manual gearbox(new), in speed units: each gear pulls 1/4 harder than
	 the automatic in its upper half(from gear_mid), as hard below that, half
	 as hard under gear_low, and holds the car back past gear_top. The same
	 ranges as the engine's sound(gear_lo in RoadDemo.c). It also has a level
	 more acceleration and top speed(TARGET, ACCEL_COEF), to be worth the work */
static const uint8_t gear_low[4] PROGMEM = { 0, 17, 36, 53 };
static const uint8_t gear_mid[4] PROGMEM = { 12, 31, 50, 255 };
static const uint8_t gear_top[4] PROGMEM = { 25, 44, 63, 255 };
/* A perfect shift: up in a gear's last few units, before it runs out(0.1 to
	 0.2 s; the rev bar is yellow then) */
static const uint8_t gear_win[3] PROGMEM = { 7, 6, 4 };

/* Per surface: target cut /256 per side, slip decay /16, extra drag above
	 the target per side, uneven-grip scrub(RCF1's road, kerb and grass) */
typedef struct { uint8_t cut, grip, drag, bias; } SurfParam;
static const SurfParam surf_param[4] PROGMEM = {
	{  0, 16,  0, 0 },	//road
	{  6, 15,  4, 0 },	//kerb
	{ 48, 12, 14, 2 },	//grass
	{  0, 16,  0, 0 },	//wall(never a resting surface)
};

/* Across the road, at the segment of the car being moved(set_hw) */
static uint8_t hw_cur = ROAD_HALF;
static void set_hw(const Car *c){ hw_cur = road_half((uint8_t)(c->y >> 3)); }
static uint8_t surface(uint16_t x){
	uint16_t d = x >= XC ? x - XC : XC - x;
	uint8_t h = hw_cur;
	return d < h ? SURF_ROAD : d < (uint16_t)(h + KERB_W) ? SURF_KERB : d < (uint16_t)(h + KERB_W + GRASS_W) ? SURF_GRASS : SURF_WALL;
}

static int8_t decay_toward_zero(int8_t v, uint8_t step){
	if(v >= 0){ int16_t r = (int16_t)v - step; return (int8_t)(r < 0 ? 0 : r); }
	{ int16_t r = (int16_t)v + step; return (int8_t)(r > 0 ? 0 : r); }
}

/* RCF1's polar vector add, with its quirk: in two quadrants a component is
	 set rather than added */
static void add_polar(uint8_t angle, uint8_t row, int8_t *dx, int8_t *dy){
	uint8_t y = (uint8_t)(((angle >> 2) & 0x0Fu) | row);
	uint8_t a = pgm_read_byte(&vec_tab[y]);
	uint8_t b = pgm_read_byte(&vec_tab[y ^ 0x0Fu]);
	if(angle < 0x40u){		*dx = (int8_t)(0u - a);		*dy = (int8_t)(*dy + b); }
	else if(angle < 0x80u){		*dy = (int8_t)(0u - a);		*dx = (int8_t)(0u - b); }
	else if(angle < 0xC0u){		*dx = (int8_t)(*dx + a);	*dy = (int8_t)(0u - b); }
	else{				*dy = (int8_t)(*dy + a);	*dx = (int8_t)(*dx + b); }
}

void car_polar(uint8_t angle, int8_t *dx, int8_t *dy){
	*dx = 0; *dy = 0;
	add_polar(angle, 0xF0u, dx, dy);
}

static const uint8_t atan_tab[33] PROGMEM = {
	 0, 1, 3, 4, 5, 6, 8, 9,10,11,12,13,15,16,17,18,
	19,20,21,22,23,24,25,25,26,27,28,29,29,30,31,31,32
};

uint8_t car_atan2(int16_t dx, int16_t dy){
	uint16_t u = (uint16_t)(dx < 0 ? -dx : dx), w = (uint16_t)(dy < 0 ? -dy : dy);
	uint8_t phi;
	while(u >= 1024u || w >= 1024u){ u >>= 1; w >>= 1; }
	if(!u && !w) return 0;
	if(u <= w) phi = pgm_read_byte(&atan_tab[(uint8_t)((u*32u)/w)]);
	else phi = (uint8_t)(64u - pgm_read_byte(&atan_tab[(uint8_t)((w*32u)/u)]));
	if(dx <= 0) return (dy >= 0) ? phi : (uint8_t)(128u - phi);
	return (dy < 0) ? (uint8_t)(128u + phi) : (uint8_t)(0u - phi);
}

void car_init(Car *c, uint16_t x, uint16_t y){
	memset(c, 0, sizeof *c);
	c->x = x; c->y = y;
	c->x_frac = 0x80; c->y_frac = 0x80;
	c->grip = c->accel = c->top = LEVEL_MID;
}

static void update_speed(Car *c, uint8_t throttle, uint8_t cut, uint8_t drag){
	if(!throttle){//coasting(RCF1 writes the whole speed to the fraction too)
		int16_t v = (int16_t)c->speed - 2 - (drag >> 4);
		if(v < 0) v = 0;
		c->speed = (uint8_t)v; c->speed_frac = (uint8_t)v;
		return;
	}
	uint8_t target = TARGET(c), coef = ACCEL_COEF(c), over = 0;
	uint8_t aslip = (uint8_t)(c->slip < 0 ? -c->slip : c->slip) >> 2;
	target = (target >= aslip) ? (uint8_t)(target - aslip) : 0u;
	if(cut) target = (uint8_t)(target - (uint8_t)(((uint16_t)target * cut) >> 8));
	if(c->manual){
		uint8_t g = c->gear, t = pgm_read_byte(&gear_top[g]);
		if(c->speed >= t && target > t){ target = t; over = 1; }	//out of revs
		if(c->speed < pgm_read_byte(&gear_low[g])) coef >>= 1;
		else if(c->speed >= pgm_read_byte(&gear_mid[g])) coef += coef >> 2;
	}
	if(c->burst) coef = c->spin ? coef >> 1 : (uint8_t)(coef + (coef >> 1));	//(at most 240)
	uint8_t diff = (uint8_t)(target - c->speed);
	int16_t delta;
	if(!(diff & 0x80u))
		delta = (int16_t)(((uint16_t)diff * coef) >> 4);
	else{
		delta = (int16_t)((int16_t)(int8_t)diff * (over ? 16 : 4));	//past the gear's top the engine brakes
		delta = (int16_t)(delta - (int16_t)drag);
	}
	uint16_t sp = (uint16_t)((uint16_t)c->speed << 8 | c->speed_frac);
	int32_t n = (int32_t)sp + delta;
	if(n < 0) n = 0;
	c->speed = (uint8_t)(n >> 8); c->speed_frac = (uint8_t)n;
}

static void update_slip(Car *c, int8_t impulse, uint8_t grip16){
	grip16 = (uint8_t)(((uint16_t)grip16 * TIRE_GRIP(c)) >> 4);
	uint16_t prod = (uint16_t)((uint8_t)(c->speed << 1)) * TIRE_COEF;
	uint16_t dec = (uint8_t)~(uint8_t)(prod >> 8);
	dec >>= 1;	//class 0
	dec = (uint16_t)(((uint32_t)dec * grip16) >> 4);
	dec = (uint16_t)(dec * SLIP_GRIP);	//slides die away faster than RCF1's
	uint8_t limit = c->speed >> SLIP_SHIFT;
	uint8_t dlo = (uint8_t)dec, dhi = (uint8_t)(dec >> 8);
	uint8_t cand = (uint8_t)((uint8_t)impulse + (uint8_t)c->slip);
	if(!(cand & 0x80u)){
		uint8_t v = (cand >= limit) ? limit : cand;
		uint8_t f = c->slip_frac;
		uint8_t borrow = (uint8_t)(f < dlo);
		uint16_t t = (uint16_t)v - dhi - borrow;
		if(t & 0x8000u){ c->slip_frac = 0; c->slip = 0; }
		else{ c->slip_frac = (uint8_t)(f - dlo); c->slip = (int8_t)(uint8_t)t; }
	}
	else{
		uint8_t mag = (uint8_t)(0u - cand);
		uint8_t v = (mag < limit) ? cand : (uint8_t)(0u - limit);
		uint16_t f = (uint16_t)c->slip_frac + dlo;
		uint16_t t = (uint16_t)v + dhi + (f >> 8);
		if(t & 0x100u){ c->slip_frac = 0; c->slip = 0; }
		else{ c->slip_frac = (uint8_t)f; c->slip = (int8_t)(uint8_t)t; }
	}
	uint8_t a = (uint8_t)(c->slip < 0 ? -c->slip : c->slip);
	c->skid = (a >= 0x18u);
}

/* A wall contact: angle = the wall's normal, side = which way into it */
static void resolve_impact(Car *c, uint8_t angle, uint8_t side){
	uint8_t rel = (uint8_t)(c->heading - angle);
	uint8_t t = (uint8_t)((side & 0x80u) + 0x40u + rel);
	uint8_t glancing_sign;
	c->contact = 1;
	if((rel & 0x7Fu) < 0x40u){
		if(!(t & 0x80u) && c->speed >= 8u && (t & 0x3Fu) < 0x10u) goto hard;
		glancing_sign = 0;
	}
	else{
		if(!(t & 0x80u) && c->speed >= 8u && (t & 0x3Fu) >= 0x30u) goto hard;
		glancing_sign = 1;
	}
	{
		uint8_t k = (uint8_t)((c->speed >> 4) + 1u);
		c->kick = (int8_t)(glancing_sign ? (uint8_t)~(uint8_t)(c->speed >> 4) : k);
		c->slip = 0; c->slip_frac = 0;
		c->speed = (uint8_t)decay_toward_zero((int8_t)c->speed, (uint8_t)(c->speed >> 4));
		return;
	}
hard:
	c->hard_hit = 1;
	c->recoil_mag = (uint8_t)(c->speed & 0xF0u);
	c->recoil_angle = (uint8_t)(c->heading + 0x80u);
	c->speed = 0; c->speed_frac = 0; c->x_frac = 0;
}

/* The car's sides, about 6 px out from its centre(across only: y does not
	 change the surface) */
static int8_t side_offset(uint8_t heading){
	int8_t dx = 0, dy = 0;
	add_polar((uint8_t)(heading + 0x40u), 0xF0u, &dx, &dy);
	return (int8_t)(((int16_t)dx * 3) >> 6);
}

static uint8_t wall_count(uint16_t x, int8_t lx){
	uint8_t n = 0;
	if(surface(x) == SURF_WALL) n += 4u;
	if(surface((uint16_t)(x + lx)) == SURF_WALL) n++;
	if(surface((uint16_t)(x - lx)) == SURF_WALL) n++;
	return n;
}

static uint8_t move_ok(uint16_t x, int8_t lx, uint8_t base){
	uint8_t n = wall_count(x, lx);
	return (uint8_t)(n == 0u || (n < 4u && n <= base));
}

static uint16_t wrap_y(uint16_t y){
	if(y >= 0x8000u) return (uint16_t)(y + TRACK_PX);	//back over the line
	if(y >= TRACK_PX) return (uint16_t)(y - TRACK_PX);
	return y;
}

/* Is a car at x, y on a solid object? It is 8 px wide and 14 long; an
	 object is 2 px deep, at the start of its segment */
#define OBJ_CAR_W	4
#define OBJ_CAR_L	8
static uint8_t obj_hit(uint16_t x, uint16_t y){
	uint8_t g = (uint8_t)(y >> 3);
	{//on the road, short of any(the nearest reaches 7 px past the edge; the width changes 1 px a segment at most)
		int16_t ax = (int16_t)x - (int16_t)XC;
		if(ax < 0) ax = -ax;
		if(ax < (int16_t)road_half(g) + 4) return 0;
	}
	for(uint8_t k=0; k<2; k++, g = (uint8_t)(g + 1u >= TRACK_LEN ? 0 : g + 1u)){//this segment's start and the next's
		int16_t dy = (int16_t)track_dy((uint16_t)g * 8u, y);
		if(dy < -OBJ_CAR_L || dy > OBJ_CAR_L) continue;
		for(uint8_t left=0; left<2; left++){
			uint8_t half, o = road_obj(g, left, &half);
			if(!o) continue;
			int16_t dx = (int16_t)x - (int16_t)(left ? XC + o : XC - o);
			int16_t r = (int16_t)half + OBJ_CAR_W;
			if(dx > -r && dx < r) return 1;
		}
	}
	return 0;
}

/* Run into one: stopped dead, and pushed sideways toward the road(harder
	 the faster it hit; even a slow one is pushed, so a car caught between
	 the objects and the barrier gets back out) */
uint16_t obj_hits;	//for the tests
static void obj_impact(Car *c){
	c->contact = 1;
	obj_hits++;
	if(c->speed >= 8u) c->hard_hit = 1;
	uint8_t m = (uint8_t)(c->speed & 0xF0u);
	c->recoil_mag = m < 0x30u ? 0x30u : m;
	c->recoil_angle = c->x > XC ? 0x40u : 0xC0u;	//-x or +x
	c->speed = 0; c->speed_frac = 0; c->slip = 0; c->slip_frac = 0;
}

/* Move by one 8.8 step per axis. The barriers run along the road, so only
	 the x part can be stopped(RCF1's vertical wall case) */
static void move_step(Car *c, int16_t ddx, int16_t ddy, int8_t lx){
	set_hw(c);
	int16_t nx = (int16_t)c->x_frac + ddx, ny = (int16_t)c->y_frac + ddy;
	uint16_t px = (uint16_t)(c->x + (nx >> 8)), py = wrap_y((uint16_t)(c->y + (ny >> 8)));
	uint8_t in = c->x > XC ? ddx < 0 : ddx > 0;	//toward the road
	if(obj_hit(px, py) && !obj_hit(c->x, c->y)//(already on one: let it get off)
		&& !(c->recoil_mag && in)){ obj_impact(c); return; }	//pushed back toward the road: through them
	c->y = py; c->y_frac = (uint8_t)ny;
	/* never stopped on its way in, however slowly: where the road narrows the
		 barrier can close in over a car, and it has to get out */
	if(in || wall_count(px, lx) == 0u || move_ok(px, lx, wall_count(c->x, lx))){
		c->x = px; c->x_frac = (uint8_t)nx;
		return;
	}
	resolve_impact(c, 0x40u, ddx > 0 ? 0xFFu : 0x00u);
}

static void nudge(Car *c, int16_t ddx, int16_t ddy){
	set_hw(c);
	int8_t lx = side_offset(c->heading);
	int32_t nx = ((int32_t)c->x << 8 | c->x_frac) + ddx;
	int32_t ny = ((int32_t)c->y << 8 | c->y_frac) + ddy;
	if(move_ok((uint16_t)(nx >> 8), lx, wall_count(c->x, lx))
		&& !(obj_hit((uint16_t)(nx >> 8), c->y) && !obj_hit(c->x, c->y))){ c->x = (uint16_t)(nx >> 8); c->x_frac = (uint8_t)nx; }
	c->y = wrap_y((uint16_t)(ny >> 8)); c->y_frac = (uint8_t)ny;
}

int16_t car_update(Car *c, uint8_t input, uint8_t frame){
	SurfParam pl, pr;
	int8_t impulse, surface_slip = 0, dx = 0, dy = 0, lx;
	uint16_t y0 = c->y;
	uint8_t yf0 = c->y_frac, seg = (uint8_t)(c->y >> 3);

	c->contact = 0; c->hard_hit = 0;
	if(c->burst && (frame & 1u)) c->burst--;
	if(c->manual){
		if((input & IN_GEAR_UP) && c->gear < 3){
			uint8_t t = pgm_read_byte(&gear_top[c->gear]);
			if(c->speed < t && c->speed >= (uint8_t)(t - pgm_read_byte(&gear_win[c->gear]))){ c->burst = SHIFT_BURST; c->spin = 0; }
			c->gear++;
		}
		if((input & IN_GEAR_DOWN) && c->gear) c->gear--;
	}
	memcpy_P(&pl, &surf_param[c->surf_left], sizeof pl);
	memcpy_P(&pr, &surf_param[c->surf_right], sizeof pr);

	/* steering: RCF1's default ramp, 5 phase steps every 4 frames */
	{
		uint8_t st = (uint8_t)(1u + ((frame & 3u) == 3u));
		if(input & IN_RIGHT) c->steer_phase = (uint8_t)((c->steer_phase + st) & 15u);
		else if(input & IN_LEFT) c->steer_phase = (uint8_t)((c->steer_phase - st) & 15u);
	}
	update_speed(c, (uint8_t)(input & IN_THROTTLE), (uint8_t)(pl.cut + pr.cut), (uint8_t)(pl.drag + pr.drag));
	/* hills(new): a slope slows the car going up and speeds it going down */
	{
		int16_t g = road_pitch(seg) >> 7;
		uint16_t sp = (uint16_t)c->speed << 8 | c->speed_frac;
		int32_t n = (int32_t)sp - g;
		if(n < 0) n = 0;
		if(n > 0x7FFF) n = 0x7FFF;
		if(c->speed || g < 0){ c->speed = (uint8_t)(n >> 8); c->speed_frac = (uint8_t)n; }
	}
	{
		uint8_t d = (uint8_t)((c->steer_phase - c->prev_phase) & 15u);
		c->prev_phase = c->steer_phase;
		if(d >= 8u) d |= 0xF0u;
		impulse = (int8_t)(d << 1);
	}
	{
		int8_t bias = (int8_t)((int8_t)pr.bias - (int8_t)pl.bias);
		if(bias) surface_slip = (int8_t)(((int16_t)bias * (c->speed >> 3)) >> 3);
	}
	c->heading = (uint8_t)(c->heading + impulse + c->kick);
	if(!(input & (IN_LEFT | IN_RIGHT)) && CENTER){//let go: turn back to face down the road
		uint16_t hv = (uint16_t)((uint16_t)c->heading << 8 | c->turn_frac);
		uint16_t r = (uint16_t)c->speed * CENTER;
		if(hv < 0x8000u) hv = hv > r ? (uint16_t)(hv - r) : 0u;
		else hv = (uint16_t)(0u - hv) > r ? (uint16_t)(hv + r) : 0u;
		c->heading = (uint8_t)(hv >> 8); c->turn_frac = (uint8_t)hv;
	}
	c->kick = decay_toward_zero(c->kick, 2);
	update_slip(c, (int8_t)(impulse + surface_slip), (uint8_t)((pl.grip + pr.grip) >> 1));

	/* RCF1 only moves at 16 speeds(8 speed units apart). Between them here, in
		 1/16 of a vector unit: a setup's or a slipstream's few units would
		 otherwise do nothing, or a whole step */
	int16_t mx, my;
	{
		uint8_t dir = (uint8_t)(c->heading - (uint8_t)c->slip), row = (uint8_t)((uint8_t)(c->speed << 1) & 0xF0u);
		int8_t ex = 0, ey = 0;
		add_polar(dir, row, &dx, &dy);
		if(row) add_polar(dir, row < 0xF0u ? (uint8_t)(row + 0x10u) : row, &ex, &ey);	//(under 8 it stands still, as RCF1's: creeping into a barrier would turn the car along it)
		uint8_t f = (uint8_t)((uint8_t)((c->speed & 7u) << 1) | (c->speed_frac >> 7));
		mx = (int16_t)(dx * 16 + (int16_t)(ex - dx) * f);
		my = (int16_t)(dy * 16 + (int16_t)(ey - dy) * f);
		dx = (int8_t)(mx >> 4); dy = (int8_t)(my >> 4);
	}
	if(c->recoil_mag){
		add_polar(c->recoil_angle, (uint8_t)((uint8_t)(c->recoil_mag << 1) & 0xF0u), &dx, &dy);
		c->recoil_mag = (c->recoil_mag >= 8u) ? (uint8_t)(c->recoil_mag - 8u) : 0u;
		mx = (int16_t)(dx * 16); my = (int16_t)(dy * 16);
	}
	c->vx = dx; c->vy = dy;
	lx = side_offset(c->heading);
	{//RCF1's motion scale, 11/16 px a vector unit, in two half steps
		int16_t ddx = (int16_t)(mx * 11) >> 4, ddy = (int16_t)(my * 11) >> 4;	//|mx| <= 2032
		int16_t hx = ddx/2, hy = ddy/2;
		move_step(c, hx, hy, lx);
		if(!c->contact) move_step(c, (int16_t)(ddx - hx), (int16_t)(ddy - hy), lx);
	}
	if(c->hard_hit && c->dmg < DMG_MAX) c->dmg++;
	/* laps */
	if(c->y < 64u && y0 >= TRACK_PX - 64u) c->lap++;
	else if(y0 < 64u && c->y >= TRACK_PX - 64u && c->lap) c->lap--;

	/* the road's corners(new). The world turns as the road does, but the
		 view follows the road, so turning the car's heading with it(as a real
		 car keeps its own) swung the car round on its own at every corner.
		 Instead the heading stays as the player steered it and a corner
		 pushes the car toward its outside, more the faster it goes(as
		 speed squared): at full speed on a tu 16 corner 3/8 of a unit across
		 for every unit along, held with the car turned about 20 degrees in.
		 dh is still how far the road turned, for the hills behind */
	int16_t dh;
	{
		int16_t dy88 = (int16_t)(track_dy(c->y, y0) * 256 + (int16_t)c->y_frac - (int16_t)yf0);
		int8_t tu = road_turn(seg);
		dh = (int16_t)(((int32_t)dy88 * tu * 163) >> 12);	//1/65536 turns
		if(tu && dy88 > 0){
			uint16_t sp = (uint16_t)c->speed << 8 | c->speed_frac;
			uint16_t cut = ((uint16_t)(uint8_t)(tu < 0 ? -tu : tu) * (uint8_t)((LEVEL_MAX - c->grip) * SCRUB)) >> 4;
			sp = sp > cut ? sp - cut : 0;
			c->speed = (uint8_t)(sp >> 8); c->speed_frac = (uint8_t)sp;
			int32_t push = ((int32_t)dy88 * tu * c->speed * 3) >> 13;	//8.8 px, + = left
			push = (push * c->speed) / CAR_TOP;
			push = (push * (16 + LEVEL_MID - c->grip)) >> 4;	//grippier tyres are pushed out less
			if(push) nudge(c, (int16_t)push, 0);
		}
	}

	/* the surface under each side for the next frame; a kerb gives a jolt */
	{
		set_hw(c);
		uint8_t r = surface((uint16_t)(c->x + lx)), l = surface((uint16_t)(c->x - lx));
		uint8_t nl = (l == SURF_WALL) ? SURF_GRASS : l, nr = (r == SURF_WALL) ? SURF_GRASS : r;
		uint8_t hit_l = (uint8_t)(c->surf_left != SURF_KERB && nl == SURF_KERB);
		uint8_t hit_r = (uint8_t)(c->surf_right != SURF_KERB && nr == SURF_KERB);
		c->surf_left = nl; c->surf_right = nr;
		if(hit_l || hit_r){
			if(c->speed_frac < 0x40u){
				if(c->speed){ c->speed--; c->speed_frac = (uint8_t)(c->speed_frac + 0xC0u); }
				else c->speed_frac = 0;
			}
			else c->speed_frac = (uint8_t)(c->speed_frac - 0x40u);
			if(hit_l && !hit_r){ c->kick = (int8_t)(c->kick + 2); c->slip = (int8_t)(c->slip - 2); }
			else if(hit_r && !hit_l){ c->kick = (int8_t)(c->kick - 2); c->slip = (int8_t)(c->slip + 2); }
		}
	}
	return dh;
}

/* ------------------------------------------------------- car against car */
/* Each car is a capsule(two 4 px circles 3 px either side of its centre),
	 and a contact is a two-body impulse: RCF1's rcp_contact.c */
#define C_RAD		64	//1/16 px
#define C_DIA		(2*C_RAD)
#define C_BOX		240
#define KICK_SHIFT	6
#define KICK_MAX	12
#define LAT_GAIN_X2	3
#define LAT_MAX		0x40

static uint8_t isqrt16(uint16_t v){
	uint16_t r = 0, bit = 1u << 14;
	while(bit > v) bit >>= 2;
	while(bit){
		if(v >= r + bit){ v -= r + bit; r = (r >> 1) + bit; }
		else r >>= 1;
		bit >>= 2;
	}
	return (uint8_t)r;
}

static int8_t clamp8(int16_t v, int8_t lim){
	if(v > lim) return lim;
	if(v < -lim) return (int8_t)-lim;
	return (int8_t)v;
}

static void apply_dv(Car *c, int16_t dvx, int16_t dvy, int16_t rx, int16_t ry){
	int8_t tx, ty;
	int16_t fwd, lx, ly, sp;
	car_polar((uint8_t)(c->heading - (uint8_t)c->slip), &tx, &ty);
	fwd = (int16_t)(((int32_t)dvx * tx + (int32_t)dvy * ty) >> 7);
	sp = (int16_t)c->speed + fwd;
	if(sp < 0) sp = 0;
	if(sp > 120) sp = 120;
	c->speed = (uint8_t)sp;
	lx = (int16_t)(dvx - (int16_t)(((int32_t)fwd * tx) >> 7));
	ly = (int16_t)(dvy - (int16_t)(((int32_t)fwd * ty) >> 7));
	{
		uint16_t ax = (uint16_t)(lx < 0 ? -lx : lx), ay = (uint16_t)(ly < 0 ? -ly : ly);
		uint16_t m = (ax > ay) ? (uint16_t)(ax + (ay >> 1)) : (uint16_t)(ay + (ax >> 1));
		m = (uint16_t)((m * LAT_GAIN_X2) >> 1);
		if(m >= 8u){
			if(m > LAT_MAX) m = LAT_MAX;
			if((uint8_t)m > c->recoil_mag){ c->recoil_mag = (uint8_t)m; c->recoil_angle = car_atan2(lx, ly); }
		}
	}
	{
		int32_t tq = (int32_t)rx * dvy - (int32_t)ry * dvx;
		int8_t k = clamp8((int16_t)(tq >> KICK_SHIFT), KICK_MAX);
		if(k){
			int8_t lim = (int8_t)(c->speed >> 1);
			c->kick = clamp8((int16_t)c->kick + k, KICK_MAX);
			c->slip = clamp8((int16_t)c->slip + (int16_t)k * 2, lim);
		}
	}
}

static int8_t spine(const Car *c, int8_t *oy){
	int8_t fx, fy;
	car_polar(c->heading, &fx, &fy);
	*oy = (int8_t)(((int16_t)fy * 3) >> 3);
	return (int8_t)(((int16_t)fx * 3) >> 3);
}

typedef struct { int16_t ddx, ddy, cx, cy, pax, pay; uint8_t dist; } Contact;

static __attribute__((noinline)) uint8_t find_contact(const Car *A, const Car *B, Contact *k_){
	int16_t ddx = (int16_t)((int16_t)(B->x - A->x) * 16 + (int16_t)(B->x_frac >> 4) - (int16_t)(A->x_frac >> 4));
	int16_t dyp = track_dy(B->y, A->y);	//across the start line too
	int8_t oax, oay, obx, oby;
	uint16_t best = 0xFFFFu;
	if(dyp > 15 || dyp < -15) return 0;
	int16_t ddy = (int16_t)(dyp * 16 + (int16_t)(B->y_frac >> 4) - (int16_t)(A->y_frac >> 4));
	if(ddx > C_BOX || ddx < -C_BOX || ddy > C_BOX || ddy < -C_BOX) return 0;
	oax = spine(A, &oay); obx = spine(B, &oby);
	k_->ddx = ddx; k_->ddy = ddy;
	for(uint8_t k=0; k<4u; k++){
		int8_t sx = (k & 2u) ? obx : oax, sy = (k & 2u) ? oby : oay;
		int8_t tx_ = (k & 2u) ? oax : obx, ty_ = (k & 2u) ? oay : oby;
		int16_t qx = (k & 1u) ? sx : (int16_t)-sx, qy = (k & 1u) ? sy : (int16_t)-sy;
		int16_t ex, ey, px_, py_, x, y;
		int16_t proj, oo = (int16_t)tx_ * tx_ + (int16_t)ty_ * ty_;
		if(k & 2u){ ex = (int16_t)(qx + ddx); ey = (int16_t)(qy + ddy); }
		else{ ex = (int16_t)(qx - ddx); ey = (int16_t)(qy - ddy); }
		proj = ex * tx_ + ey * ty_;
		if(proj > oo) proj = oo;
		if(proj < -oo) proj = -oo;
		{
			uint16_t rem = proj < 0 ? -proj : proj, q = 0;
			if(rem == (uint16_t)oo) q = 256;
			else for(uint8_t bit=0; bit<8u; bit++){
				rem <<= 1; q <<= 1;
				if(rem >= (uint16_t)oo){ rem -= oo; q++; }
			}
			int16_t t = proj < 0 ? -(int16_t)q : (int16_t)q;
			px_ = (int16_t)(((int16_t)tx_ * t) >> 8);
			py_ = (int16_t)(((int16_t)ty_ * t) >> 8);
		}
		if(k & 2u){ x = (int16_t)(ex - px_); y = (int16_t)(ey - py_); }
		else{ x = (int16_t)(px_ - ex); y = (int16_t)(py_ - ey); px_ = qx; py_ = qy; }
		if(x >= C_DIA || x <= -C_DIA || y >= C_DIA || y <= -C_DIA) continue;
		{
			uint16_t d2 = (uint16_t)(x*x + y*y);
			if(d2 < best){ best = d2; k_->cx = x; k_->cy = y; k_->pax = px_; k_->pay = py_; }
		}
	}
	if(best >= (uint16_t)C_DIA * C_DIA) return 0;
	k_->dist = isqrt16(best);
	if(!k_->dist){ k_->cx = 1; k_->cy = 0; k_->dist = 1; }
	return 1;
}

static __attribute__((noinline)) int16_t mul_n(int16_t v, int16_t n){ return (int16_t)(((int32_t)v * n) >> 7); }

static __attribute__((noinline)) uint8_t resolve(Car *A, Car *B, const Contact *k){
	int16_t nx = (int16_t)(((int16_t)k->cx << 7) / (int16_t)k->dist);
	int16_t ny = (int16_t)(((int16_t)k->cy << 7) / (int16_t)k->dist);
	int16_t vn = (int16_t)(mul_n((int16_t)(A->vx - B->vx), nx) + mul_n((int16_t)(A->vy - B->vy), ny));
	{//apart: half the overlap each, +0.5 px
		int16_t push = (int16_t)((C_DIA - k->dist) * 8 + 128);
		int16_t mx = mul_n(push, nx), my = mul_n(push, ny);
		nudge(A, (int16_t)-mx, (int16_t)-my);
		nudge(B, mx, my);
	}
	if(vn <= 0) return 0;
	{
		int16_t j = (int16_t)((vn*5 + 4) >> 3);	//restitution 1/4
		int16_t dvx = mul_n(j, nx), dvy = mul_n(j, ny);
		int16_t rx = (int16_t)(k->pax + (int16_t)((C_RAD * nx) >> 7));
		int16_t ry = (int16_t)(k->pay + (int16_t)((C_RAD * ny) >> 7));
		apply_dv(A, (int16_t)-dvx, (int16_t)-dvy, rx, ry);
		A->vx = clamp8((int16_t)(A->vx - dvx), 127); A->vy = clamp8((int16_t)(A->vy - dvy), 127);
		apply_dv(B, dvx, dvy, (int16_t)(rx - k->ddx), (int16_t)(ry - k->ddy));
		B->vx = clamp8((int16_t)(B->vx + dvx), 127); B->vy = clamp8((int16_t)(B->vy + dvy), 127);
	}
	return (uint8_t)(vn > 255 ? 255 : vn);
}

uint8_t cars_collide(Car *cars, uint8_t n, uint8_t mine){
	uint8_t strongest = 0;
	Contact k;
	for(uint8_t a=0; a<n; a++)
		for(uint8_t b=(uint8_t)(a + 1u); b<n; b++){
			if(!find_contact(&cars[a], &cars[b], &k)) continue;
			uint8_t v = resolve(&cars[a], &cars[b], &k);
			if((a == mine || b == mine) && v > strongest) strongest = v;
		}
	return strongest;
}
