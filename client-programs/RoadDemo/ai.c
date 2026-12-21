/* Opponent drivers, ported from RCF1(rcp_ai.c, Normal difficulty). They
	 drive the same cars the player does, by pad input: aim at a point up the
	 racing line(tools/make_data.py), hold their pace to its corner speeds,
	 steer in taps and holds a few frames apart like a person, make the odd
	 mistake, pull out to pass and tuck in behind.

	 The road here is straightened(car.h): a point up the line is found the
	 same way, but by the time a car gets there the road will have turned,
	 so half that turn is added to the aim. */
#include <string.h>
#include <avr/pgmspace.h>
#include "car.h"
#include "ai.h"

extern const int8_t ai_line[][2];	//track.inc: offset right(px), speed cap
extern const uint8_t road_head[];

typedef struct {
	uint8_t top;	//straight-line speed cap
	uint8_t pace;	//corner speed, /256 of the line's
	uint8_t look;	//aim this many segments ahead(+ speed/32)
	uint8_t dead;	//steering dead band
	uint8_t react;	//frames a decision is held
	uint8_t catch_;	//slide correction, /16
	uint8_t wander;	//drift across the line, /256 of the room
	uint8_t err;	//mistake chance a decision, /4096
	uint8_t aggro;	//pulls out to pass
	uint8_t lift;	//lifts when the aim is this far off
	uint8_t gain;	//steering estimate, /16
} AiPers;

/* RCF1's three personalities and its Normal skill */
static const AiPers pers_tab[3] PROGMEM = {
	{ 71, 240, 1, 3, 1, 16,  80, 1, 0, 24, 15 },	//steady
	{ 75, 255, 2, 4, 1, 12, 140, 4, 1, 40, 21 },	//hothead
	{ 74, 250, 1, 2, 0, 16,  48, 1, 1, 24, 16 },	//smooth
};
const uint16_t ai_setup[3] PROGMEM = { SETUP(3,2,1), SETUP(1,1,4), SETUP(2,3,1) };
#define SK_REACT	4
#define SK_PACE		246
#define SK_TOP_CUT	2
#define SK_BAND		160
#define SK_ERR		2
#define SK_MISTAKE	208
#define REVERSE_EXTRA	6
#define GRIP_PACE	6	//a level of grip in corner speed, /256

static uint16_t rng = 0xACE1u;
void ai_seed(uint16_t seed){ rng = seed ? seed : 0xACE1u; }
static uint16_t rnd(void){
	rng ^= (uint16_t)(rng << 7); rng ^= (uint16_t)(rng >> 9); rng ^= (uint16_t)(rng << 8);
	return rng;
}

static uint8_t wrap(int16_t i){
	while(i < 0) i += TRACK_LEN;
	while(i >= (int16_t)TRACK_LEN) i -= TRACK_LEN;
	return (uint8_t)i;
}
/* the line at segment i: x(the driver's left is +x) and its speed cap */
static int16_t line_x(uint8_t i){ return (int16_t)XC - (int8_t)pgm_read_byte(&ai_line[i][0]); }
static uint8_t line_v(uint8_t i){ return (uint8_t)pgm_read_byte(&ai_line[i][1]); }

void ai_init(Ai *ai, uint8_t personality){
	memset(ai, 0, sizeof *ai);
	ai->pers = personality; ai->idle = 255u;
	ai->think = personality; ai->input = IN_THROTTLE;
	ai->timer = (uint8_t)(30u + personality * 17u);
	ai->last_seg = 0xFFu;
}

static void respawn(Ai *ai, Car *c){
	uint8_t i = wrap((int16_t)(c->y >> 3) + 1), lap = c->lap, done = c->done, keep[CAR_KEEP];
	memcpy(keep, (uint8_t *)(c + 1) - CAR_KEEP, CAR_KEEP);	//its setup and damage
	car_init(c, (uint16_t)line_x(i), (uint16_t)i * 8u + 4u);
	memcpy((uint8_t *)(c + 1) - CAR_KEEP, keep, CAR_KEEP);
	c->lap = lap; c->done = done;	//a car stuck after the flag must not finish again
	ai->offset = 0; ai->goal = 0; ai->stuck = 0; ai->mistake = 0;
}

#define P(f) pgm_read_byte(&pt->f)

uint8_t ai_drive(Ai *ai, Car *cars, uint8_t self, uint8_t ncars, int16_t player_value){
	Car *c = &cars[self];
	const AiPers *pt = &pers_tab[ai->pers];
	uint8_t seg = (uint8_t)(c->y >> 3);
	int16_t me = car_progress(c);

	/* stuck(nosed into the barrier, wedged): back on the line after 2.5 s */
	if(seg != ai->last_seg){ ai->last_seg = seg; ai->stuck = 0; }
	else if(++ai->stuck >= 150u){ respawn(ai, c); return 0; }

	if(!(ai->timer & 3u)){//drift toward the wander goal
		if(ai->offset < ai->goal) ai->offset++;
		else if(ai->offset > ai->goal) ai->offset--;
	}
	if(!--ai->timer){
		int8_t off = (int8_t)pgm_read_byte(&ai_line[seg][0]);
		uint8_t hw = road_half(seg);
		uint8_t rl = (uint8_t)((hw - 4 + off) >> 1), rr = (uint8_t)((hw - 4 - off) >> 1);	//room either side, px/2
		uint16_t r = rnd();
		int16_t span = (int16_t)rl + rr;
		int16_t g = (int16_t)((((uint16_t)(r & 0xFFu) * (uint16_t)span) >> 8) - rr);
		ai->goal = (int8_t)(((int16_t)g * 2 * P(wander)) >> 8);
		ai->timer = (uint8_t)(64u + ((r >> 8) & 127u));
	}
	if(ai->mistake) ai->mistake--;

	if(ai->think){ ai->think--; goto press; }
	{
		uint8_t win = (uint8_t)(SK_REACT + P(react));
		ai->think = (uint8_t)(win - 1u);
		ai->press_n = 0; ai->press_at = 0; ai->dir = 0;
		/* RCF1's line points are about 20 px apart(a car passes one every ~6
			 frames), segments here 8: its look-ahead in points times 5/2 */
		uint8_t look = wrap((int16_t)seg + (((uint8_t)(P(look) + 1 + (c->speed >> 5)) * 5 + 1) >> 1));
		{//off the road(cutting a corner's inside): aim just ahead, back on, short of the signs and bushes
			int16_t ax0 = (int16_t)c->x - (int16_t)XC;
			if(ax0 < 0) ax0 = (int16_t)-ax0;
			if(ax0 > (int16_t)road_half(seg)) look = wrap((int16_t)seg + 2);
		}
		int16_t ax, ay, cap, band, top;
		uint8_t h, dead = P(dead), catch_ = P(catch_), in = 0;
		int8_t e;
		/* the aim: the line ahead, shifted by our offset(+ = left) */
		ax = (int16_t)(line_x(look) + ai->offset);
		ay = (int16_t)((int16_t)(look - seg) * 8 + 4 - (int16_t)(c->y & 7));
		if(look < seg) ay += TRACK_PX;
		{//judged from where the car will be halfway through the window
			int16_t k = (int16_t)(win >> 1);
			int16_t px = (int16_t)((int16_t)c->x + (int16_t)(((int16_t)c->vx * 11 * k) >> 8));
			int16_t py = (int16_t)(((int16_t)c->vy * 11 * k) >> 8);
			h = car_atan2((int16_t)(ax - px), (int16_t)(ay - py));
		}
		h = (uint8_t)(h + (int8_t)(pgm_read_byte(&road_head[look]) - pgm_read_byte(&road_head[seg])) / 2);
		e = (int8_t)(uint8_t)(h - c->heading + (uint8_t)c->slip);

		band = (int16_t)((player_value - me) >> 6);	//RCF1: a quarter of the gap in ~20 px line points
		if(band > 4) band = 4;
		if(band < -6) band = -6;
		band = (int16_t)(((int16_t)band * SK_BAND) >> 8);

		if(!ai->mistake && (rnd() & 4095u) < (uint16_t)(P(err) * SK_ERR)){
			uint16_t duration = (uint16_t)(((uint16_t)(40u + (rnd() & 31u)) * SK_MISTAKE) >> 8);
			ai->mistake = (uint8_t)(duration ? duration : 1u);
		}
		if(ai->mistake){ dead = (uint8_t)(dead * 4u); catch_ >>= 1; }

		{
			int16_t lim = (int16_t)(c->speed >> 1) + 8;
			int16_t want = (int16_t)(((int16_t)e * catch_) >> 2);
			int16_t gap, mag;
			if(want > lim) want = lim;
			if(want < -lim) want = (int16_t)-lim;
			gap = (int16_t)(want - (int16_t)c->slip);
			mag = (int16_t)((gap < 0 ? -gap : gap) - (int16_t)dead);
			if(ai->last_dir && (gap > 0 ? 1 : -1) != ai->last_dir) mag = (int16_t)(mag - REVERSE_EXTRA);
			if(mag > 0){
				uint16_t n = (uint16_t)(((uint16_t)mag * P(gain) + 24u) / 48u);
				int8_t d = (int8_t)(gap > 0 ? 1 : -1);
				uint8_t at = 0;
				if(!n) n = 1;
				if(ai->last_dir && d != ai->last_dir && ai->idle < 4u) at = (uint8_t)(4u - ai->idle);
				if(n > (uint16_t)(win - at)) n = (uint16_t)(win - at);
				ai->dir = d; ai->press_at = at; ai->press_n = (uint8_t)n;
			}
		}
		{
			uint8_t v1 = line_v(wrap((int16_t)seg + 1)), v2 = line_v(look);
			uint16_t pace = (uint16_t)(((uint16_t)P(pace) * SK_PACE) >> 8) + (uint16_t)(c->grip * GRIP_PACE) - LEVEL_MID * GRIP_PACE;
			cap = (int16_t)((((uint16_t)(v1 < v2 ? v1 : v2)) * pace) >> 8);
		}
		cap = (int16_t)(cap + band);
		{ uint8_t t = (uint8_t)(P(top) - (79u - CAR_TOP)); top = (int16_t)((t > SK_TOP_CUT ? t - SK_TOP_CUT : 0u) + band + c->draft + c->top * 2 - (int16_t)(LEVEL_MID * 2 + c->dmg * DMG_STEP)); }
		if(cap > top) cap = top;

		for(uint8_t o=0; o<ncars; o++){//the car just ahead
			int16_t fwd, lat;
			if(o == self) continue;
			fwd = track_dy(cars[o].y, c->y);
			lat = (int16_t)((int16_t)cars[o].x - (int16_t)c->x);	//+ = left
			if(fwd <= 0 || fwd > 48 || lat > 12 || lat < -12) continue;
			if(P(aggro) && c->speed + 2u > cars[o].speed){//pull out on the side with room
				int8_t off = (int8_t)pgm_read_byte(&ai_line[seg][0]);
				int16_t hw = road_half(seg), rl = hw - 4 + off, rr = hw - 4 - off;
				ai->goal = (int8_t)((lat > 0) ? -(rr - 2) : (rl - 2));
				if(ai->goal > hw) ai->goal = (int8_t)hw;
				if(ai->goal < -hw) ai->goal = (int8_t)-hw;
				ai->timer = 90;
			}
			else if(fwd < 24)
				cap = (int16_t)(cars[o].speed - 2);	//tuck in behind
		}
		if(c->speed < (uint8_t)(cap < 0 ? 0 : cap) && (e < (int8_t)P(lift) && e > -(int8_t)P(lift)))
			in |= IN_THROTTLE;
		ai->input = in;
	}
press:
	{
		uint8_t f = (uint8_t)(SK_REACT + P(react) - 1u - ai->think);
		uint8_t in = (uint8_t)(ai->input & IN_THROTTLE);
		if(ai->dir && f >= ai->press_at && f < (uint8_t)(ai->press_at + ai->press_n)){
			in |= (ai->dir > 0) ? IN_RIGHT : IN_LEFT;
			ai->last_dir = ai->dir; ai->idle = 0;
		}
		else if(ai->idle < 255u) ai->idle++;
		return in;
	}
}
#undef P
