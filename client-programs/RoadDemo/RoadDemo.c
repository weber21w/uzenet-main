/*
 * RoadDemo: a pseudo 3D road for Uzebox
 *
 * The road model follows Mot's "Creating a pseudo 3D racer" tutorial for
 * PICO-8 (lexaloffle.com BBS, parts 1 and 2): the track is a list of corners
 * made of straight 1-unit segments, corners skew the road rather than rotate
 * it, a cursor is walked forward from the camera and projected with
 * scale = F/z, the road is drawn front to back and roadside objects back to
 * front.
 *
 * Drawing is different: there is no frame buffer. The video mode(videoMode/)
 * shows each screen row as a few runs of one colour, so every frame this
 * program turns the projected road and objects into runs for each row.
 *
 * A four car race on a closed circuit. The cars use RCF1's physics(car.c:
 * speed, powerslides, kerbs, grass, barriers, car to car contact) and
 * opponents(ai.c). The view always looks down the road from behind the
 * player's car; every car is drawn at its heading relative to the road, one
 * of 32 angles, so slides and spins show. The minimap at the top right shows
 * the circuit and the cars. Part of the circuit is a tunnel(build_frame:
 * its walls, ceiling and mouths).
 *
 * Menu: B races the computer, Y is a cup of 4 races, A races another player
 * on Uzenet(network/: both consoles run the same race, they only send their
 * pads).
 * Either way the car is set up first: points for grip, acceleration and top
 * speed, and an automatic or manual gearbox.
 * Pad: Left/Right steer, B or Up accelerate, the shoulder buttons change gear
 * (manual: SL down, SR up), Select hides the ghost, Start leaves the race
 * (online and in a cup: press it twice).
 */
#include <stdbool.h>
#include <string.h>
#include <stddef.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <spiram.h>

#include "data/data.inc"
#include "car.h"
#include "ai.h"
_Static_assert(BODY == 0x03 && BODY_DK == 0x04, "rows.S has these placeholders");

#define SMALL __attribute__((noinline, optimize("Os")))	//code that is not hot: kept small(the game is -O3)
#define W		SCREEN_W	//240 pixels across
#define ROWS		SCREEN_ROWS	//104 rows, 2 scanlines each
#define HOR		28		//the horizon row
#define F		120		//pixels across per unit at z=1(a 90 degree view)
#define FY		60		//rows per unit at z=1(rows are 2 scanlines tall)
#define ROAD_Y		(2*256)		//the road is 2 units below the camera
#define ROAD_Z		(2*256)		//and drawing starts 2 units ahead of it
#define NSEG		28		//segments drawn ahead
/* The road's half width is road_hw[segment](data/track.inc), in px at 8 a
	 unit: 3 units, wider in places */

#define C(r,g,b)	(((b)<<6)|((g)<<3)|(r))	//BBGGGRRR from 3,3,2 bit parts
#define GRASS_A		C(1,5,0)
#define GRASS_B		C(1,4,0)
#define GRASS_FAR	C(2,4,1)	//the ground beyond the road's end, at the horizon
#define RUMBLE_A	C(7,7,3)
#define RUMBLE_B	C(6,1,0)
#define ROAD_A		C(3,3,1)
#define ROAD_B		C(3,3,1)
#define ROAD_DARK	C(2,2,1)
#define LANE		C(7,7,3)
#define HUD		C(7,7,3)
#define BAN_BACK	C(0,0,1)
#define MAP_LINE	C(6,6,2)
#define MAP_ME		C(7,0,0)
/* the tunnel */
#define WALL_A		C(6,5,2)	//its walls, lit under each lamp(a segment in 4),
#define WALL_B		C(3,3,1)	//and between them
#define TROAD_LIT	C(4,4,2)	//the road under a lamp
#define VERGE		C(2,2,0)	//between the kerbs and the walls(the grass, to car.c)
#define TROAD_A		C(2,2,1)
#define TROAD_B		C(1,1,1)
#define CEIL		C(1,1,0)
#define LAMP		C(7,7,2)	//down the middle of the ceiling, every 4 segments
#define FAR_WALL	C(0,0,0)	//far down a long tunnel
#define FACE		C(3,2,0)	//the hillside round the way in
#define FRAME		C(5,5,2)	//and the concrete frame of its mouth
#define TUN_H		(5*4096)	//the ceiling, units above the road(1/4096)
#define FACE_H		(7*4096)	//the hillside's top

/* -------------------------------------------------------------------- track */
/* Roadside object types, sizes in 1/16 units as in the tutorial's bg_ tables:
	 pos is the distance out from the road's edge */
enum{ BG_NONE, BG_TREE, BG_SIGN, BG_BUSH, BG_TUNNEL };	//BG_TUNNEL on both sides: a corner in the tunnel(no objects)
typedef struct{ u8 spr, pos, w, h, spc, solid; } BgType;	//solid: half width(px) of what a car hits, 0: none
const BgType bg_types[] PROGMEM = {
	{0, 0, 0, 0, 1, 0},
	{SPR_TREE, 48, 24, 48, 8, 0},	//3 out(behind the barrier), 1.5 x 3, every 8 segments(each row of one costs: a near one is most of the screen). The barrier stops cars first
	{SPR_SIGN_R, 24, 24, 20, 3, 1},	//signs point the way the road turns, every 3: solid at the post, 1.5 out(well clear of the kerb)
	{SPR_BUSH, 32, 20, 10, 4, 5},	//solid, 2 out
};

/* tu: turn per segment in 1/128 units. pi: pitch where the corner starts, in
	 1/128 units of rise per unit forward(tutorial part 3: 128 is 45 degrees);
	 it eases into the next corner's pitch over the corner */
typedef struct{ u8 ct; s8 tu; s8 pi; u8 bgl, bgr; } Corner;
#include "data/track.inc"	//road[], the minimap(tools/make_data.py)
#define NCORNERS (sizeof(road)/sizeof(road[0]))
_Static_assert(TRACK_LEN < 256, "sumct is bytes");
/* in track.inc(flash): sumct[] segments before each corner, dpi[] its pitch
	 change per segment(1/4096 units), seg_cnr[] each segment's corner */
#define SUMCT(c)	pgm_read_byte(&sumct[c])
#define DPI(c)		((s16)pgm_read_word(&dpi[c]))

#define corner_pi(c)	((s16)(s8)pgm_read_byte(&road[c].pi) * 32)	//1/4096 units

#define corner_ct(c)	pgm_read_byte(&road[c].ct)
#define corner_tu(c)	((s16)(s8)pgm_read_byte(&road[c].tu) * 2)	//as 8.8

void advance(u8 *cnr, u8 *seg){
	if(++*seg >= corner_ct(*cnr)){
		*seg = 0;
		if(++*cnr >= NCORNERS)
			*cnr = 0;
	}
}

/* ---------------------------------------------------------------- game state */
u8 cam_cnr, cam_seg;	//the camera's corner and segment
s16 cam_x;		//sideways from the road's centre, 8.8 units
u16 cam_z;		//along the segment, 8.8
s16 speed;		//8.8 segments a frame
u16 hills_x, far_x;	//the near hills' scroll and the mountains'(half as fast), 8.8 pixels
u16 frames, late_frames;//late: the road was not ready when the picture began
u16 buf_used, buf_used_max;
u16 plain_rows;		//rows that did not fit in the ring
u8 build_vs_max;	//most vsyncs one build took
u16 overruns;		//pictures that took more than 2 frames(the target is 30 a second)
u8 slack_min = 255;	//fewest lines to spare before the second frame ended(tests/)
extern volatile u8 sync_pulse;	//the kernel's scanline counter

/* ------------------------------------------------------------------ race */
#define NCARS		4
#define NLAPS		4
u8 me;			//the player's car(online: the seat)
u8 nhumans;		//cars 0.. are driven by players, the rest by ai.c
#define CAM_BACK	230	//the camera is this far behind the player's car(1/256 segments): it shows at z = 2.9
Car cars[NCARS];
Ai ais[NCARS - 1];		//car k's driver is ais[k-1](k >= nhumans)
/* body colours: the player red, then yellow, green and blue(rows.S reads them) */
const u8 car_col[NCARS + 1][2] PROGMEM = {
	{ C(7,1,0), C(5,0,0) }, { C(7,6,0), C(5,4,0) }, { C(1,6,0), C(0,4,0) }, { C(2,3,3), C(1,2,2) },
	{ C(6,7,3), C(4,5,2) } };	//the ghost
u8 body_col, body_dk;		//rows.S: the colours of the car being drawn

enum{ RACE_COUNT, RACE_ON };
u8 race_state, race_timer;	//the countdown, then frames since the start(saturating)
/* The start: the lights go out after go_at frames(from the seed, so nobody
	 can count it). Throttle already down then, or within JUMP frames, is a
	 jump start: no drive for the race's first JUMP_WAIT frames */
#define GO_MIN		176	//the last lamp comes on at 156
#define JUMP		5
#define JUMP_WAIT	75
u8 go_at, react[NCARS];	//when each player's throttle came down(race_clock; 0: not yet, 1..JUMP: a jump start)
u8 nfinished, finish_place[NCARS];	//cars over the line, and each one's place(0: racing)
/* Launch control: from LAUNCH_FROM on the throttle revs a player's engine on
	 the grid(up REV_UP a frame, down REV_DOWN). In the band as the lights go
	 out(two bars, green): a burst off the line. Over it: wheelspin */
#define LAUNCH_FROM	112	//race_timer(online, the samples before are setups: roaddemo_net.inc)
#define REV_UP		5
#define REV_DOWN	2
#define REV_GOOD	128
#define REV_SPIN	192
#define LAUNCH_BURST	20	//2 frames each
u8 grid_rev[2];
enum{ M_MENU, M_LOBBY, M_RACE, M_SETUP, M_TABLE };	//from M_SETUP: a panel over the whole picture
/* The cup: CUP_RACES races against the computer, 5 3 2 1 points. The
	 computer's cars get a level of acceleration and of top speed more each race, the player a
	 setup point for each first or second place */
#define CUP_RACES	4
u8 cup;			//0: a single race, else which race this is
u8 cup_pts[NCARS], cup_extra;	//cup_extra: setup points won
/* The ghost: the player's best lap since the power came on, a sample every 4
	 frames in the SPI RAM(none without it): y, x from the middle + 128, heading.
	 Two places take turns: the lap being driven, and the best */
#define GHOST_MAX	2048	//samples a lap(136 s)
#define GHOST_AT(slot, i)	((u16)(slot) * GHOST_MAX * 4 + (i) * 4)
u8 gh_ok, gh_on;		//there is SPI RAM; a ghost is in this picture
u8 gh_off;			//hidden(Select)
static u8 pic_late;		//the last picture took too long: this one goes without the ghost
static u8 gh_slot;		//where the best is
u16 gh_time, gh_len;		//the best lap, frames(0: none yet), and its samples
static u16 gh_n;		//samples of the lap being driven
static u8 ghost_spr;	//the ghost's sprite this picture, 255: none
u16 gh_x, gh_y;			//where the ghost is now, track pixels(car.h), y in 1/4
u8 gh_h;
u8 mode;
u8 online;		//an Uzenet race(network/roaddemo_net.inc)
SMALL void net_poll(void);
PGM_P banner[3];		//two lines(the menu: three) of text in the middle, or none
#define HAP_OFF		0
#define HAP_LARGE	1
#define HAP_SMALL	2
#define HAP_BOTH	3
u8 hap_want;		//what present() asks for(sent by pad_sample, below)
u8 ban_ram;		//bit l: banner[l] is in RAM, not flash
static char ban_buf[2][14];	//text for it in RAM (13 chars + NUL)
u8 banner_timer;		//frames until it goes(0: stays)
u8 bump;			//frames of crash left: a rumble and the camera shaken
/* Lap times, in frames(60 a second) since the start: kept by the race
	 itself, so both consoles agree online */
u16 race_clock;		//frames since GO
u16 lap_t0[NCARS], best_lap[NCARS], race_time[NCARS];	//when each car's lap began, its best(0: none yet), its whole race
u16 last_lap;		//the player's lap just done, shown for lap_show frames
u8 lap_show, lap_best;	//lap_best: it was the best so far(it blinks)
u8 frame8;			//RCF1's steering ramp counter

/* What is kept in the EEPROM(one kernel block, written a byte a picture):
	 the best lap and race, frames(0: none; not a cup's with extra points),
	 and the last car setup */
#define SETUP_POINTS	6
typedef struct{ u16 id; u8 version; u16 lap, race; u8 set[4]; } Record;	//set: grip, acceleration, top speed, manual
#define REC_ID		0x5244	//'DR'
#define REC_VERSION	3	//raise it when the track or the handling changes: old times are dropped
Record rec;
static u16 rec_addr;		//the block's address, 0: the EEPROM is full
static u8 rec_left;		//bytes still to write
u8 rec_new;			//this race's records: bit 0 the lap, bit 1 the race
static u8 set_sel, set_net;	//the setup screen: the line chosen, and whether it leads to Uzenet
u16 cam_y;			//the camera, track pixels(car.h)

/* ------------------------------------------------- projected road, per frame */
/* Rows SPAN_ROW0.. are shown(the text strip is above them): only those are
	 kept, and row_cx[r], row_hw[r] are only for r >= SPAN_ROW0 */
s16 row_cx_[ROWS - SPAN_ROW0];	//road centre on each row(pixels, may be off screen)
u16 row_hw_[ROWS - SPAN_ROW0];	//road half width(pixels, 10 bits) and the segment's stripes(STRIPE_ bits)
#define row_cx	(row_cx_ - SPAN_ROW0)
#define row_hw	(row_hw_ - SPAN_ROW0)
#define HW_MASK		0x3FF
#define ROW_CEIL	0x0400	//a row of the tunnel's ceiling(row_hw: the walls' half width)
#define ROW_TUN		0x0800	//a row of road in the tunnel
#define STRIPE_1	0x2000	//odd segment: rumble colour
#define STRIPE_2	0x4000	//lane marks
#define STRIPE_3	0x8000	//every 3 segments: grass and road shade
u8 road_top;		//rows from here down are road
/* The camera's pitch: the horizon is at hor16(rows*16), HOR*16 plus pitch:
	 down as the car speeds up, up under braking, shaken on the kerbs and in
	 a crash. Only shown: the race does not see it */
s16 hor16 = HOR*16, pitch;
u8 hor_row = HOR;	//rows above this are sky and hills
static u16 last_v;

/* Windows: the mouths of the tunnel. Rows ftop..top are all colour c, rows
	 top..bot only between l and r: what is beyond shows through, and outside
	 is colour c, or the tunnel's walls if c is 0. Applied far to near: the way
	 out(or the far end of a long tunnel), the frame of the way in, then the
	 hillside round that */
typedef struct{ u8 ftop, top, bot, l, r, c; } Win;
#define NWIN 3
Win win[NWIN];
u8 nwin;
bool deep;		//the last window is the far end of a long tunnel: dark between the walls

/* The tunnel's walls, in bands(lit under each lamp, dark between) that run up the screen: on the
	 left where each band ends(x, near to far), on the right where each
	 starts. Bands alternate WALL_A and WALL_B; wall_c bit 0: the left's first
	 is WALL_A, bit 1: the right's */
#define NWB 5
u8 wl_x[NWB], wr_x[NWB], nwl, nwr, wall_c;

typedef struct{
	u8 spr;		//which sprite_art
	s16 x0;		//left edge
	s16 top;	//first row
	u8 h;		//rows tall
	u16 sx;		//screen pixels per art pixel, 8.8
	u16 sy;		//art rows per screen row, 8.8
	u8 lod;		//small: drawn in one colour
	u8 body;	//a race car: 1 + its number(its colours)
} Sprite;
#define MAXSPR 18
Sprite sprites[MAXSPR];	//front to back
u8 vtop[MAXSPR], vh[MAXSPR];	//the rows each one covers on screen
u8 nspr;

/* --------------------------------------------------------- one row of runs */
/* A row is two lists of runs, each a pair(x where it starts, colour) ending
	 with x = W: the base(the sky and hills or the road, made in order left to
	 right) and an overlay for the objects and the car, painted over back to
	 front like a frame buffer and TRANSPARENT where nothing is drawn.
	 emit_row() in rows.S merges them. */
#define MAXE 40		//base runs
#define MAXO 24		//overlay runs(rows.S has the same)
u8 eb[2*MAXE+2], ne;
extern u8 ov_a[], ov_b[], *ovp, no;
void paint_block(const u8 *blk, u8 k);	//rows.S: k runs x0, c0, ... xk over the overlay
u8 *emit_row(u8 *p);			//rows.S: writes the row at p, returns its end

static inline void base_run(u8 c, u8 x){ if(ne < MAXE){ eb[2*ne] = x; eb[2*ne+1] = c; ne++; } }//past MAXE the last run carries on
static inline void base_end(){ eb[2*ne] = W; }

static inline void overlay_clear(){ ovp = ov_a; ov_a[0] = 0; ov_a[1] = TRANSPARENT; ov_a[2] = W; no = 1; }

void paint(s16 a, s16 b, u8 c){
	if(a < 0) a = 0;
	if(b > W) b = W;
	if(a >= b) return;
	u8 blk[3] = { a, c, b };
	paint_block(blk, 1);
}

/* ---------------------------------------------------------- the row ring */
/* New rows are written into span_buf as a ring, just ahead of the newest one.
	 The oldest row still on screen is the old copy of the row being replaced,
	 so the new one must fit before it. Rows that do not fit fall back to a
	 plain row, which the next frame puts right */
static u16 ring_head, ring_used;
static u8 plain_row[3] = { 1, 0, W-1 };

/* Point row r at p. The frame starts on the hsync that takes sync_pulse to
	 span_line0, so wait out the line before it: the write is never split by it */
static inline void span_set_row(u8 r, u8 *p){
	while(sync_pulse == (u8)(span_line0 + 1)) ;
	span_rows[r] = p;
}

/* Where the old copy of row r(or the first old row after it) starts: the
	 limit for new writes. SPAN_BUF_SIZE when none is in the ring */
static u16 old_start(u8 r){
	for(; r<ROWS; r++){
		u8 *q = span_rows[r];
		if(q >= span_buf && q < span_buf + SPAN_BUF_SIZE) return q - span_buf;
	}
	return SPAN_BUF_SIZE;
}

void put_row(u8 r){
	u8 need = 1 + 2*(ne + no);	//most it can take: the union of both lists' boundaries
	u16 lim = old_start(r);
	if(ring_head > lim) lim = SPAN_BUF_SIZE;	//the old rows are behind us, before the wrap
	if(ring_head + need > lim){
		if(lim == SPAN_BUF_SIZE){//wrap
			ring_head = 0;
			lim = old_start(r);
		}
		if(ring_head + need > lim){
			plain_rows++;
			plain_row[1] = r < hor_row ? 0x00 : GRASS_FAR;
			span_set_row(r, plain_row);
			return;
		}
	}
	u8 *p = span_buf + ring_head, *e = emit_row(p);
	span_set_row(r, p);
	ring_head = e - span_buf;
	ring_used += e - p;
}

/* -------------------------------------------------------------- row layers */
void background_row(u8 r){//the sky and hills, scrolled sideways
	s8 br = r - (hor_row - HOR);	//the hills move with the horizon(above them, more sky)
	const u8 *d = bg_runs + pgm_read_word(&bg_rows[br < 0 ? 0 : br]);
	u8 n = pgm_read_byte(d++), off = far_x >> 8, i = 0, c = 0;
	u16 cum = 0, len = 0;
	const u8 *q = d;
	for(; i<n; i++){//find the run at the scroll position
		c = pgm_read_byte(q++);
		len = pgm_read_byte(q++);
		if(!len) len = 256;
		if(cum + len > off) break;
		cum += len;
	}
	len = cum + len - off;
	u8 x = 0;
	while(1){
		base_run(c, x);
		if(len >= (u16)(W - x)) break;
		x += len;
		if(++i >= n){ i = 0; q = d; }
		c = pgm_read_byte(q++);
		len = pgm_read_byte(q++);
		if(!len) len = 256;
	}
	base_end();
}

/* The tunnel's walls are 11/6 of the road's half width out: 5.5 units, where
	 car.c's barrier is */
static inline u16 wall_hw(u16 hw){ return ((u32)hw * 469) >> 8; }

/* Distance haze: the ground's colours fade toward the sky's in 3 steps,
	 by how wide the road is drawn(about 10 units away, then 18). Each:
	 grass light and dark, road light and dark, rumble red and white */
#define HAZE_MID	36
#define HAZE_FAR	20
const u8 haze[3][6] PROGMEM = {
	{ GRASS_A, GRASS_B, ROAD_A, ROAD_DARK, RUMBLE_A, RUMBLE_B },
	{ C(1,5,1), C(1,4,1), C(4,4,1), C(3,3,1), C(7,7,3), C(6,3,1) },
	{ C(2,5,1), C(2,4,1), C(4,4,2), C(4,4,1), C(7,7,3), C(6,4,2) },
};

void road_row(u8 r){
	s16 cx = row_cx[r];
	u16 hw = row_hw[r] & HW_MASK, st = row_hw[r];
	s16 rw = ((hw*43) >> 8) + 1, lw = hw >> 5, lo = (hw*21) >> 6;	//hw/6, hw/32, hw/3(hw <= 1000)
	s16 bnd[8] = { cx-hw-rw, cx-hw, cx-lo-lw, cx-lo+lw, cx+lo-lw, cx+lo+lw, cx+hw, cx+hw+rw };
	u8 grass, rumble, rd;
	if(hw >= HAZE_MID){//near: no haze(most rows)
		grass = (st & STRIPE_3) ? GRASS_A : GRASS_B;
		rumble = (st & STRIPE_1) ? RUMBLE_A : RUMBLE_B;
		rd = (st & STRIPE_3) ? ROAD_A : ROAD_DARK;
	}else{
		const u8 *hz = haze[hw < HAZE_FAR ? 2 : 1];
		grass = pgm_read_byte(&hz[(st & STRIPE_3) ? 0 : 1]);
		rumble = pgm_read_byte(&hz[(st & STRIPE_1) ? 4 : 5]);
		rd = pgm_read_byte(&hz[(st & STRIPE_3) ? 2 : 3]);
	}
	u8 lane = (st & STRIPE_2) ? LANE : rd;
	u8 col[9] = { grass, rumble, rd, lane, rd, lane, rd, rumble, grass };
	s16 prev = 0;
	for(u8 k=0; k<9; k++){
		s16 b = (k < 8) ? bnd[k] : W;
		if(b > W) b = W;
		if(b > prev){
			base_run(col[k], prev);
			prev = b;
		}
	}
	base_end();
}

/* The walls' bands left of L, as runs(x, colour) at out: how many. Past
	 the last band, more of it */
static inline u8 band_col(u8 c){ return (c & 1) ? WALL_A : WALL_B; }
static u8 walls_left(u8 *out, s16 L){
	u8 n = 0, prev = 0;
	if(L > W) L = W;
	for(u8 k=0; k<=nwl && prev < L; k++){
		s16 e = k < nwl ? wl_x[k] : L;
		if(e > L) e = L;
		if(e > prev){
			out[2*n] = prev;
			out[2*n+1] = nwl ? band_col(wall_c ^ (k < nwl ? k : nwl-1)) : FAR_WALL;
			n++; prev = e;
		}
	}
	return n;
}

/* And right of R: before the farthest band, more of it */
static u8 walls_right(u8 *out, s16 R){
	if(R < 0) R = 0;
	u8 n = 0, prev = R;
	for(u8 k=nwr+1; k-- && prev < W; ){
		u8 e = k ? wr_x[k-1] : W;	//band k ends at the start of band k-1
		if(e > prev){
			out[2*n] = prev;
			out[2*n+1] = nwr ? band_col((wall_c >> 1) ^ (k < nwr ? k : nwr-1)) : FAR_WALL;
			n++; prev = e;
		}
	}
	return n;
}

/* A row of the tunnel: the walls left of L, col[k] up to bnd[k] and the last
	 up to R, then the walls */
static void tunnel_row(s16 L, s16 R, const s16 *bnd, const u8 *col, u8 n){
	ne = walls_left(eb, L);
	s16 prev = L < 0 ? 0 : L > W ? W : L;
	for(u8 k=0; k<n; k++){
		s16 b = (k < n-1) ? bnd[k] : R;
		if(b > W) b = W;
		if(b > prev){
			base_run(col[k], prev);
			prev = b;
		}
	}
	if(prev < W) ne += walls_right(&eb[2*ne], prev);
	base_end();
}

/* a row of road in the tunnel: a verge out to the walls */
void tunnel_road_row(u8 r){
	s16 cx = row_cx[r];
	u16 hw = row_hw[r] & HW_MASK, st = row_hw[r];
	s16 rw = ((hw*43) >> 8) + 1, lw = hw >> 5, lo = (hw*21) >> 6, ww = wall_hw(hw);
	s16 bnd[8] = { cx-hw-rw, cx-hw, cx-lo-lw, cx-lo+lw, cx+lo-lw, cx+lo+lw, cx+hw, cx+hw+rw };
	u8 rumble = (st & STRIPE_1) ? RUMBLE_A : RUMBLE_B;
	u8 rd = !(st & (STRIPE_1 | STRIPE_2)) ? TROAD_LIT : (st & STRIPE_3) ? TROAD_A : TROAD_B;
	u8 lane = (st & STRIPE_2) ? LANE : rd;
	u8 col[9] = { VERGE, rumble, rd, lane, rd, lane, rd, rumble, VERGE };
	tunnel_row(cx - ww, cx + ww, bnd, col, 9);
}

/* the ceiling, with a lamp down the middle */
void ceil_row(u8 r){
	s16 cx = row_cx[r];
	u16 hw = row_hw[r] & HW_MASK, st = row_hw[r];
	s16 lw = (hw >> 4) + 1;
	s16 bnd[2] = { cx-lw, cx+lw };
	u8 lamp = (st & (STRIPE_1 | STRIPE_2)) ? CEIL : LAMP;
	u8 col[3] = { CEIL, lamp, CEIL };
	tunnel_row(cx - hw, cx + hw, bnd, col, 3);
}

/* Keep the base runs between l and r, colour c outside(all c if l >= r), or
	 the walls if c is 0. With c2(and c): then colour c2 outside l2..r2 too, in
	 the same pass(l2 <= l, r2 >= r: the hillside round the way in's frame) */
static void clip_row2(u8 l, u8 r, u8 c, u8 l2, u8 r2, u8 c2){
	if(l >= r){//all c, or round a bend: the walls meet
		if(c){ ne = 0; base_run(c, 0); }
		else{ ne = walls_left(eb, r); ne += walls_right(&eb[2*ne], r); }
		base_end();
		if(c2 && l2 < r2) clip_row2(l2, r2, c2, 0, 0, 0);
		else if(c2){ ne = 0; base_run(c2, 0); base_end(); }
		return;
	}
	if(!l && r >= W) return;	//the whole row shows through: nothing to clip(a mouth close up)
	u8 a = 0, b;
	while(a+1 < ne && eb[2*(a+1)] <= l) a++;	//the run l is in
	for(b = a; b+1 < ne && eb[2*(b+1)] < r; b++) ;	//and the one r-1 is in
	u8 n = b - a + 1, wl[2*(NWB+1)], o;
	if(c2){
		o = 0;
		if(l2 > 0){ wl[0] = 0; wl[1] = c2; o = 1; }
		if(l > l2){ wl[2*o] = l2; wl[2*o+1] = c; o++; }
	}
	else if(c) o = l > 0, wl[0] = 0, wl[1] = c;
	else o = walls_left(wl, l);
	if(o + n > MAXE - NWB - 1) n = MAXE - NWB - 1 - o;
	memmove(&eb[2*o], &eb[2*a], 2*n);
	memcpy(eb, wl, 2*o);
	eb[2*o] = l;
	ne = o + n;
	if(c2){
		if(r2 > r) base_run(c, r);
		if(r2 < W) base_run(c2, r2);
	}
	else if(r < W){
		if(c) base_run(c, r);
		else ne += walls_right(&eb[2*ne], r);
	}
	base_end();
}
static inline void clip_row(u8 l, u8 r, u8 c){ clip_row2(l, r, c, 0, 0, 0); }

static void window_rows(u8 r){
	for(u8 k=nwin; k--; ){
		const Win *w = &win[k];
		if(r >= w->top && r < w->bot){
			if(deep && k == nwin-1){ ne = 0; base_run(FAR_WALL, 0); base_end(); }
			const Win *o = w - 1;	//the next one out: the way in's hillside round its frame?
			if(k && w->c && o->c && r >= o->top && r < o->bot && o->l <= w->l && o->r >= w->r){
				clip_row2(w->l, w->r, w->c, o->l, o->r, o->c);
				k--;
			}
			else clip_row(w->l, w->r, w->c);
		}
		else if(r >= w->ftop && r < w->top){ ne = 0; base_run(w->c, 0); base_end(); }
	}
}

/* Paint row r of a sprite(rows.S): each stretch of opaque runs as one block.
	 A small sprite(lod) is one colour, the art's widest run */
void sprite_row(const Sprite *s, u8 r);
/* sprite_row for sprites[act[0..n-1]], race cars in their colours(car_col) */
void sprites_row(const u8 *act, u8 n, u8 r);
_Static_assert(sizeof(Sprite) == 12, "rows.S: SPRITE_SIZE");
_Static_assert(offsetof(Sprite, body) == 11 && offsetof(Sprite, x0) == 1 && offsetof(Sprite, top) == 3 && offsetof(Sprite, sx) == 6
	&& offsetof(Sprite, sy) == 8 && offsetof(Sprite, lod) == 10, "rows.S expects this layout");

/* -------------------------------------------------------------- the frame */
static inline u16 inv(u16 z88){//16384/z for z in 8.8
	u16 i = z88 >> 2;
	if(i < 64) return 0;
	if(i >= INV_MAX) i = INV_MAX-1;
	if(i < 1024) return pgm_read_word(&inv_z[i - 64]);
	if(i < 2048) return pgm_read_word(&inv_z[(i >> 1) - 64]) >> 1;
	return pgm_read_word(&inv_z[(i >> 2) - 64]) >> 2;
}

/* Put a sprite with its top left at x0, top, w by h pixels. clip: rows from
	 here down are hidden(by a crest nearer the camera) */
static void place(u8 spr, s16 x0, s16 top, u16 w, u16 h, u8 clip, u8 body){
	if(w < 3 || h < 2) return;
	if(h > 255) h = 255;
	if(w > 250) w = 250;	//keeps art width * sx in 16 bits
	if(x0 + (s16)w <= 0 || x0 >= W) return;//off screen
	const u8 *art = (const u8 *)pgm_read_word(&sprite_art[spr].data);
	u8 aw = pgm_read_byte(&art[0]), ah = pgm_read_byte(&art[1]);
	Sprite *s = &sprites[nspr];
	s->spr = spr;
	s->x0 = x0;
	s->h = h;
	s->top = top;
	s->sx = ((u32)(w << 8) * pgm_read_word(&rcp_dy[aw])) >> 16;	//(w << 8) / aw, w <= 250
	s->sy = ((u32)((u16)ah << 8) * pgm_read_word(&rcp_dy[h])) >> 16;	//(ah << 8) / h
	s->lod = w < 24 || body > NCARS;	//(the ghost: one colour, quick to draw)
	s->body = body;
	s16 t = top < SPAN_ROW0 ? SPAN_ROW0 : top, e = top + (s16)h > clip ? clip : top + (s16)h;
	if(t >= e) return;
	vtop[nspr] = t;
	vh[nspr] = e - t;
	nspr++;
}

/* A roadside object, out from the road's edge(rw: its half width, px). The
	 last NCARS places are kept for the cars */
void add_sprite(u8 type, s8 side, s16 px, s16 py, u16 scx, u16 scy, s16 tu, u8 clip, u8 rw){
	if(!type || nspr >= MAXSPR - NCARS - 1) return;
	u8 spr = pgm_read_byte(&bg_types[type].spr);
	if(type == BG_SIGN && tu < 0) spr = SPR_SIGN_L;
	//sizes: 1/16 units * pixels per unit(8.8) -> pixels
	u16 w = (u16)(((u32)pgm_read_byte(&bg_types[type].w) * scx) >> 8) >> 4;
	u16 h = (u16)(((u32)pgm_read_byte(&bg_types[type].h) * scy) >> 8) >> 4;
	s16 out = (s16)(((u32)(rw*2 + pgm_read_byte(&bg_types[type].pos)) * scx) >> 8) >> 4;
	place(spr, px + side * out - (s16)(w/2), py - (s16)h, w, h, clip, 0);
}

/* Race car k(NCARS: the ghost), f/256 of a segment past the point at x, y, z(build_frame's
	 cursor; xd, yd its slopes): projected like the road and drawn at its
	 heading relative to the road */
static SMALL void add_car(u8 k, s16 f, s32 x, s32 xd, s32 y, s16 yd, u16 z, u8 clip){
	u16 cx = gh_x;
	u8 fr = 0, hd = gh_h;
	if(k < NCARS){ const Car *c = &cars[k]; cx = c->x; fr = c->x_frac; hd = c->heading; }
	s16 zz = (s16)z + f;
	if(nspr >= MAXSPR || zz < 200) return;	//too near the camera
	x += ((s32)f * xd) >> 8;
	x += (s16)((XC - cx) * 32) - (fr >> 3);	//8.8 units right of the centre
	y += ((s32)f * yd) >> 8;
	u16 iz = inv(zz);
	u16 scx = ((u32)(F*4) * iz) >> 8, scy = ((u32)(FY*4) * iz) >> 8;
	if(x > 60000) x = 60000;
	if(x < -60000) x = -60000;
	s16 px32 = (x * scx) >> 16;
	s16 px = W/2 + (px32 < -2000 ? -2000 : px32 > 2000 ? 2000 : px32);
	s32 yy = (y * scy) >> 16;
	s16 py = hor16 - (yy < -4000 ? -4000 : yy > 4000 ? 4000 : yy);
	u8 rot = (u8)(hd + 4) >> 3;	//NROT 32
	u8 spr = SPR_CAR00 + rot;
	const u8 *art = (const u8 *)pgm_read_word(&sprite_art[spr].data);
	u8 aw = pgm_read_byte(&art[0]), ah = pgm_read_byte(&art[1]);
	u16 kx = ((u32)scx * (65536 / CAR_PXU)) >> 16, ky = ((u32)scy * (65536 / CAR_ROWU)) >> 16;	//screen per art pixel, 8.8
	u16 w = ((u32)aw * kx) >> 8, h = ((u32)ah * ky) >> 8;
	s16 ax = (s16)(((u32)pgm_read_byte(&car_anchor[rot][0]) * kx) >> 8);
	s16 ay = (s16)(((u32)pgm_read_byte(&car_anchor[rot][1]) * ky) >> 8);
	u8 n = nspr;
	place(spr, px - ax, (py >> 4) - ay, w, h, clip, k + 1);
	if(k == NCARS && nspr != n) ghost_spr = n;
}

/* Rows top..bot between two points, y0 rows*16 the one nearer the top: the
	 centre and half width go from x0, h0 there to x1, h1 dy rows*16 down */
static void fill_rows(u8 top, u8 bot, s16 y0, u16 dy, s16 x0, s16 x1, u16 h0, u16 h1, u16 fl){
	if(top < SPAN_ROW0) top = SPAN_ROW0;	//under the strip
	if(dy >= RCP_MAX) dy = RCP_MAX-1;
	u16 rcp = dy < RCP_MAX/2 ? pgm_read_word(&rcp_dy[dy]) : pgm_read_word(&rcp_dy[dy >> 1]) >> 1;
	s16 dcx = x1 - x0, dhw = h1 - h0;
	/* step down the rows in 1/4096 pixels: each row is rcp/4096 of the way */
	u16 f = ((u32)(u16)(top*16 - y0) * rcp) >> 4;	//how far the first row is
	s32 sc = (s32)dcx * rcp, sh = (s32)dhw * rcp;
	s32 ac = ((s32)(s16)(x0*16) << 8) + (s32)dcx * f, ah = ((s32)(h0*16) << 8) + (s32)dhw * f;	//<< 12 as byte moves
	for(u8 r=top; r<bot; r++){
		row_cx[r] = (s16)(ac >> 8) >> 4;	//byte moves and a short shift, not a 32 bit one
		u16 h = (u16)(ah >> 8) >> 4;
		row_hw[r] = (h > 1000 ? 1000 : h) | fl;
		ac += sc;
		ah += sh;
	}
}

static inline u8 clamp_x(s16 x){ return x < 0 ? 0 : x > W ? W : x; }
static inline s16 project_y(s32 y, u16 scy){//rows*16 of a height y(1/4096 units)
	s32 yy = (y * scy) >> 16;
	return hor16 - (yy < -4000 ? -4000 : yy > 4000 ? 4000 : yy);
}

static void add_win(s16 ftop, s16 top, u8 bot, s16 l, s16 r, u8 c){
	if(nwin >= NWIN) return;
	if(top < 0) top = 0;
	if(ftop < 0) ftop = 0;
	if(top > bot) top = bot;
	if(ftop > top) ftop = top;
	Win *w = &win[nwin++];
	w->ftop = ftop; w->top = top; w->bot = bot; w->l = clamp_x(l); w->r = clamp_x(r); w->c = c;
}

/* Is there an object of this type on segment ct? m3 is ct mod 3 */
static inline bool due(u8 type, u16 ct, u8 m3){
	u8 spc = pgm_read_byte(&bg_types[type].spc);
	return spc == 1 || (spc == 2 && !(ct & 1)) || (spc == 3 && !m3) || (spc == 4 && !(ct & 3)) || (spc == 8 && !(ct & 7));
}

/* The minimap and the race text are written straight into the empty
	 overlay, left to right(no merging), so objects are painted over them;
	 the minimap's dots go on top at the end */
#define MM_X	(W - 8 - MM_W)
static u8 dot_x[NCARS], dot_m[NCARS];	//the dots' places this frame: x, minimap row

/* A 3x5 font, a row of bits per glyph row, for '.' to 'Z'(others: blank) */
#define FONT_LO	'.'
static const u8 font['Z' - FONT_LO + 1][5] PROGMEM = {
	{0,0,0,0,2},
	{1,1,2,4,4},
	{7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,3,1,7},{5,5,7,1,1},{7,4,7,1,7},{7,4,7,5,7},{7,1,1,2,2},{7,5,7,5,7},{7,5,7,1,7},
	{0,2,0,2,0},{0},{7,7,7,7,7},{0,0,7,0,0},{0},{0},{0},	//'<', '=': the setup screen's boxes
	{7,5,7,5,5},{6,5,6,5,6},{7,4,4,4,7},{6,5,5,5,6},{7,4,6,4,7},{7,4,6,4,4},{7,4,5,5,7},{5,5,7,5,5},{7,2,2,2,7},
	{1,1,1,5,7},{5,5,6,5,5},{4,4,4,4,7},{5,7,7,5,5},{7,5,5,5,5},{7,5,5,5,7},{7,5,7,4,4},{7,5,5,7,1},{7,5,6,5,5},
	{7,4,7,1,7},{7,2,2,2,2},{5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,7,2,2},{7,1,2,4,7} };
static u8 text_mid[2];	//the big text in the middle this frame(the rest is in the strip)
/* The start lights, F1 style: a lamp comes on every 24 frames from the
	 countdown's 60th, and all go out as the race starts(race_timer 180) */
#define LIGHTS_Y	9
#define LIGHTS_H	7
#define LIGHTS_X	(W/2 - 35)	//5 lamps 13 apart, the gantry 3 past them
#define LIGHT_EVERY	24
#define LAMP_ON		C(7,0,0)
#define LAMP_OFF	C(2,0,0)
static u8 lights;	//0: no gantry, else 1 + the lamps lit

static u8 *ov_end;	//where the overlay being written ends
static void ov_run(u8 a, u8 b, u8 c){
	if(no >= MAXO - 2) return;
	ov_end[0] = a; ov_end[1] = c; ov_end[2] = b; ov_end[3] = TRANSPARENT;
	ov_end += 4; no += 2;
}

/* A run of text: into the overlay(over transparent), or into the base
	 runs(over the banner's colour) */
static void text_run(u8 a, u8 b, u8 c, bool base){
	if(base){ base_run(c, a); base_run(BAN_BACK, b); }
	else ov_run(a, b, c);
}

/* glyph row gr of a line of text at x, pixels pw wide. Flash text ends at its 0 */
static SMALL void text_row(const u8 *t, u8 n, u8 x, u8 gr, u8 pw, u8 c, bool base, bool flash){
	for(; n; n--, t++, x += pw * 4){
		u8 ch = flash ? pgm_read_byte(t) : *t;
		if(!ch) break;
		u8 bits = (u8)(ch - FONT_LO) <= 'Z' - FONT_LO ? pgm_read_byte(&font[ch - FONT_LO][gr]) : 0, a = 0, b = 0;
		for(u8 k=0; k<3; k++)
			if(bits & (4 >> k)){
				if(b == x + k*pw) b += pw;
				else{
					if(b) text_run(a, b, c, base);
					a = x + k*pw; b = a + pw;
				}
			}
		if(b) text_run(a, b, c, base);
	}
}

/* The banner: two lines of text on a dark band across the screen, rows
	 BAN_Y.. instead of the picture(as base runs: there is room for more of
	 them than in the overlay) */
#define BAN_Y	31
#define BAN_H	27	//glyphs are 4 pixels by 2 rows(narrower runs drift)
/* The setup screen, and the cup's table between races: 6 lines over the whole picture. Each row of letters
	 makes its line again(there is no RAM to keep them) */
#define PANEL_Y	9
#define PANEL_H	13
static const char panel_txt[6][12] PROGMEM = { "GRIP", "ACCEL", "SPEED", "GEARS", "POINTS LEFT", "B: RACE" };
static const char car_name[NCARS][7] PROGMEM = { "RED", "YELLOW", "GREEN", "BLUE" };
static u8 set_left(){ return SETUP_POINTS + cup_extra - rec.set[0] - rec.set[1] - rec.set[2]; }
static SMALL u8 panel_row(u8 r, u8 prev){
	u8 b = r - PANEL_Y, l = 0;
	while(b < 200 && b >= PANEL_H && l < 6){ b -= PANEL_H; l++; }
	u8 gr = (u8)(b - 1) >> 1, key = 1;
	if(l < 6 && b && gr < 5) key = 2 + l*5 + gr;
	if(key == prev) return key;
	ne = 0;
	base_run(BAN_BACK, 0);
	if(key != 1){
		u8 t[14];
		memset(t, ' ', sizeof t);
		u8 col = l == set_sel ? C(7,6,0) : l < 4 ? HUD : C(4,4,2);
		const char *p = panel_txt[l];
		if(mode == M_TABLE){
			col = HUD;
			if(!l){ p = PSTR("RACE   OF 4"); t[5] = '0' + cup; }
			else if(l < 5){//the car in place l: how many are ahead of each
				u8 k = 0;
				for(; k<NCARS-1; k++){
					u8 a = 1;
					for(u8 o=0; o<NCARS; o++) a += cup_pts[o] > cup_pts[k] || (cup_pts[o] == cup_pts[k] && o < k);
					if(a == l) break;
				}
				p = car_name[k];
				col = pgm_read_byte(&car_col[k][0]);
				if(cup_pts[k] > 9) t[9] = '0' + cup_pts[k] / 10;
				t[10] = '0' + cup_pts[k] % 10;
			}
			else p = cup < CUP_RACES ? PSTR("B: NEXT") : PSTR("B: MENU");
		}
		for(u8 k=0, ch; k<11 && (ch = pgm_read_byte(p + k)); k++) if(ch != ' ') t[k] = ch;
		if(mode == M_TABLE) ;
		else if(l < 3){
			u8 more = l && rec.set[3];	//the manual gearbox's own level of acceleration and speed: a fifth box
			for(u8 k=0; k<LEVEL_MAX + more; k++) t[7 + k] = k < rec.set[l] + more ? '<' : '=';	//a full and an empty box
		}
		else if(l == 3) memcpy_P(&t[7], rec.set[3] ? PSTR("MANUAL") : PSTR("AUTO  "), 6);
		else if(l == 4){ u8 n = set_left(); if(n > 9) n = 9; t[12] = '0' + n; }
		else if(set_net) memcpy_P(&t[3], PSTR("UZENET"), 6);
		text_row(t, 14, 16, gr, 4, col, true, false);
	}
	base_end();
	return key;
}

/* Returns 0 for other rows, else which row of the banner this looks like:
	 a row that looks like the one before it shares its runs */
static u8 banner_row(u8 r, u8 prev){
	if(mode >= M_SETUP) return panel_row(r, prev);
	u8 b = r - BAN_Y;
	if(b >= (banner[2] ? BAN_H + 13 : BAN_H) || !banner[0]) return 0;
	u8 l = b < 14 ? 0 : b < 27 ? 1 : 2, gr = (u8)(b - 2 - l * 13) >> 1;
	if(gr >= 5 || !banner[l]) gr = 255;
	u8 key = gr == 255 ? 1 : 2 + l*5 + gr;
	if(key == prev) return key;
	ne = 0;
	base_run(BAN_BACK, 0);
	if(gr != 255){
		bool fl = !(ban_ram & (1 << l));
		u8 n = fl ? strlen_P(banner[l]) : strlen(banner[l]);
		text_row((const u8 *)banner[l], n, W/2 - n*8 + 2, gr, 4, HUD, true, fl);
	}
	base_end();
	return key;
}

static SMALL void lights_row(u8 lr){//the start lights: a black gantry, 5 lamps, as one stretch of runs(12)
	u8 *o = ov_end, x = LIGHTS_X;
	u8 e = lr == 1 || lr == LIGHTS_H - 2;	//the lamps' rounded top and bottom
	*o++ = x; *o++ = 0x00;
	if(lr && lr < LIGHTS_H - 1)
		for(u8 k=0; k<5; k++, x += 13){
			*o++ = x + 3 + e; *o++ = k < lights - 1 ? LAMP_ON : LAMP_OFF;
			*o++ = x + 13 - e; *o++ = 0x00;
		}
	*o++ = LIGHTS_X + 5*13 + 3; *o++ = TRANSPARENT;
	no += (o - ov_end) >> 1;
	ov_end = o;
}

static void hud_row(u8 r){
	ov_end = ov_a + 2; no = 1;
	u8 g = (u8)(r - 8) >> 1;
	if(text_mid[0] && g < 5)
		text_row(text_mid, 2, W/2 - 14, g, 4, HUD, false, false);
	u8 lr = r - LIGHTS_Y;
	if(lights && lr < LIGHTS_H) lights_row(lr);
	u8 m = r - MM_Y;
	if(m < MM_H){
		const u8 *d = mm_runs + pgm_read_byte(&mm_rows[m]);
		for(u8 n = pgm_read_byte(d++); n; n--, d += 2)
			ov_run(MM_X + pgm_read_byte(&d[0]), MM_X + pgm_read_byte(&d[1]), MAP_LINE);
	}
	*ov_end = W;
}

/* A row of the near hills(row up from the horizon, 1..NEAR_ROWS), over
	 the mountains that fill those rows: straight into the base runs */
static SMALL void near_row(u8 up){
	u8 a = pgm_read_byte(&near_hills[up-1][0]), l = pgm_read_byte(&near_hills[up-1][1]);
	s16 prev = 0;
	for(s16 x = (s16)a - ((hills_x >> 8) & (NEAR_P-1)) - NEAR_P; x < W; x += NEAR_P){
		s16 e = x + l;
		if(e <= prev) continue;
		if(x > prev){ base_run(FAR_C, prev); prev = x; }
		base_run(NEAR_C, prev);
		prev = e;
	}
	if(prev < W) base_run(FAR_C, prev);
	base_end();
}

static void minimap_dots(u8 m){
	for(u8 i=NCARS, k=me; i--; k = (k + 1) & (NCARS - 1))//the player's last: on top
		if(dot_m[k] == m) paint(dot_x[k] - (i == 0), dot_x[k] + 2, pgm_read_byte(&car_col[k][0]));
}

void build_frame(){
	/* walk the cursor along the road from the camera(tutorial part 1) */
	s16 tu = corner_tu(cam_cnr);
	s32 xd = -(((s32)cam_z * tu) >> 8);		//the camera turns smoothly into the next segment
	s32 x = -(cam_x + ((s32)cam_z * xd >> 8));	//skewed camera position
	u16 z = ROAD_Z - cam_z;
	u8 cnr = cam_cnr, seg = cam_seg;
	/* heights(part 3): y is the road's height from the camera and yd its
		 pitch, both 1/4096 units, skewed the same way as x */
	s16 yd = corner_pi(cnr) + DPI(cnr) * seg;
	s32 y = -((s32)ROAD_Y * 16 + (((s32)cam_z * yd) >> 8));
	u8 m3 = (SUMCT(cnr) + seg) % 3;	//segment number mod 3, kept up as we go
	u8 par3 = ((SUMCT(cnr) + seg) / 3) & 1;	//and which third it is in, odd or even
	u16 pst = 0;	//the previous point's stripes

	s16 ppx = 0, ppy = 0;	//the previous point: px pixels, py rows*16
	u16 phw = 0;
	u8 lowest = ROWS;	//rows from here down are drawn
	/* the tunnel: is the stretch from the previous point here in it(and from
		 here on), the previous point's ceiling(rows*16) and walls, the rows of
		 ceiling drawn(from the top down), and whether a mouth was passed:
		 the objects beyond it would show over the hillside */
	bool ptun = false, tun = false, mouth = false;
	s16 ppc = 0;
	u16 pww = 0;
	u8 cdone = 0;
	nspr = 0;
	nwin = 0;
	nwl = nwr = 0;
	deep = false;
	memset(row_hw_, 0, sizeof(row_hw_));

	/* the cars by distance from point 0(1/256 segments; point i is at 256 i) */
	s16 cd[NCARS + 1];
	u8 co[NCARS + 1], nc = 0, ci = 0;
	ghost_spr = 255;
	u16 seg0 = (u16)(SUMCT(cam_cnr) + cam_seg) * 8;	//point 0, track pixels
	for(u8 k=0; k<NCARS + gh_on; k++){
		s16 d = k < NCARS ? track_dy(cars[k].y, seg0) * 32 + (s16)(cars[k].y_frac >> 3) : track_dy(gh_y >> 2, seg0) * 32 + (gh_y & 3) * 8;
		if(d < -256 || d >= NSEG*256) continue;
		u8 i = nc++;
		while(i && cd[co[i-1]] > d){ co[i] = co[i-1]; i--; }
		co[i] = k; cd[k] = d;
	}

	for(u8 i=0; i<NSEG; i++){
		u16 iz = inv(z);
		u16 scx = ((u32)(F*4) * iz) >> 8;	//pixels per unit, 8.8(F * iz >> 6, with byte moves)
		u16 scy = ((u32)(FY*4) * iz) >> 8;	//rows per unit, 8.8
		s16 px32 = (x * scx) >> 16;		//x(8.8 units) * pixels per unit(8.8)
		s16 px = W/2 + (px32 < -2000 ? -2000 : px32 > 2000 ? 2000 : px32);
		s16 py = project_y(y, scy);	//rows*16(y/4096 * scy/256 * 16)
		u16 ct = SUMCT(cnr) + seg;
		u8 rw = pgm_read_byte(&road_hw[ct]);
		u16 hw = ((u32)scx * rw) >> 11;
		const Corner *cp = &road[cnr];
		u8 bl = pgm_read_byte(&cp->bgl), br = pgm_read_byte(&cp->bgr);
		tun = bl == BG_TUNNEL;
		u16 cst = ((ct & 3) << 13) | (par3 ? STRIPE_3 : 0) | (tun ? ROW_TUN : 0);	//its stripes(STRIPE_1 and 2 are bits 0 and 1 of ct)

		u8 clip = lowest;	//objects here are hidden by what is nearer, not by this segment
		if(i){//fill the rows between this point and the one before(front to back)
			s16 top = (py + 15) >> 4, bot = (ppy + 15) >> 4;
			if(bot > lowest) bot = lowest;	//only above what is drawn: a crest hides the road behind it
			if(top < 0) top = 0;
			if(top < bot){
				fill_rows(top, bot, py, ppy - py, px, ppx, hw, phw, pst);
				lowest = top;
			}
		}
		/* the tunnel's ceiling, from the previous point down to here */
		s16 pc = 0;
		u16 ww = wall_hw(hw);
		if(tun || ptun)
			pc = project_y(y + TUN_H, scy);
		if(i && ptun){
			/* the walls from the previous point to here: a band of colour sc, from
				 the farthest so far out to lx on the left(and rx on the right), if it
				 is not hidden by nearer wall. A new band only where the colour
				 changes, 3 pixels from the last and with room for it */
			u8 sc = !(pst & (STRIPE_1 | STRIPE_2)), lx = clamp_x(px - ww), rx = clamp_x(px + ww);
			if(!nwl){ wl_x[0] = lx; nwl = 1; wall_c = (wall_c & 2) | sc; }
			else if(lx > wl_x[nwl-1]){
				if(((wall_c ^ (nwl-1)) & 1) != sc && nwl < NWB && lx >= wl_x[nwl-1] + 3) wl_x[nwl++] = lx;
				else wl_x[nwl-1] = lx;
			}
			if(!nwr){ wr_x[0] = rx; nwr = 1; wall_c = (wall_c & 1) | sc << 1; }
			else if(rx < wr_x[nwr-1]){
				if((((wall_c >> 1) ^ (nwr-1)) & 1) != sc && nwr < NWB && rx + 3 <= wr_x[nwr-1]) wr_x[nwr++] = rx;
				else wr_x[nwr-1] = rx;
			}
			s16 top = (ppc + 15) >> 4, bot = (pc + 15) >> 4;
			if(top < cdone) top = cdone;
			if(bot > lowest) bot = lowest;
			if(top < bot){
				fill_rows(top, bot, ppc, pc - ppc, ppx, px, pww, ww, (pst & ~ROW_TUN) | ROW_CEIL);
				cdone = bot;
			}
		}
		if(i && tun != ptun){//a mouth of the tunnel
			s16 top = (pc + 15) >> 4;
			if(tun){//the way in: a frame 3/4 of a unit wide, in a hillside
				s16 fx = hw >> 2, fy = (s16)(((u32)scy * 3) >> 10);
				add_win((project_y(y + FACE_H, scy) + 15) >> 4, top - fy, lowest, px - ww - fx, px + ww + fx, FACE);
				add_win(top - fy, top, lowest, px - ww, px + ww, FRAME);
			}else
				add_win(top, top, lowest, px - ww, px + ww, 0);
			mouth = true;
		}
		ppc = pc; pww = ww;
		if(!i)//cars nearer than the first point
			for(; ci<nc && cd[co[ci]] < 0; ci++)
				add_car(co[ci], cd[co[ci]], x, xd, y, yd, z, lowest);
		/* roadside objects for this segment(tutorial part 2) */
		s16 ctu = corner_tu(cnr);
		if(!mouth && !tun && (i < 12 || !(ct & 1))){//far away, every other segment's: they are small and each row of one costs as much as a big one's
			if(bl && due(bl, ct, m3))
				add_sprite(bl, -1, px, py >> 4, scx, scy, ctu, clip, rw);
			if(br && due(br, ct, m3))
				add_sprite(br, 1, px, py >> 4, scx, scy, ctu, clip, rw);
		}
		if(++m3 == 3){ m3 = 0; par3 ^= 1; }
		for(; ci<nc && cd[co[ci]] < (s16)(i+1)*256; ci++)//cars between this point and the next, hidden by the road up to here
			add_car(co[ci], cd[co[ci]] - (s16)i*256, x, xd, y, yd, z, lowest);

		ppx = px; ppy = py; phw = hw; pst = cst; ptun = tun;
		if(!lowest) break;
		x += xd;
		if(x > 60000) x = 60000;	//keeps x * scx in 32 bits(scx < 32768)
		if(x < -60000) x = -60000;
		z += 256;
		xd += ctu;
		y += yd;
		if(y > 100000) y = 100000;
		if(y < -100000) y = -100000;
		yd += DPI(cnr);
		u8 was = cnr;
		advance(&cnr, &seg);
		if(cnr != was) yd = corner_pi(cnr);	//no drift from rounding
	}
	road_top = lowest;
	if(tun && cdone < lowest && nwl && nwr){//far down a long tunnel: dark between the walls
		u8 t = cdone;	//seen from outside, not above the way in(the last window): far off the ceiling has no rows yet
		if(nwin && win[nwin-1].top > t) t = win[nwin-1].top;
		add_win(t, t, lowest, wl_x[nwl-1], wr_x[nwr-1], 0);
		deep = true;
	}
	for(u8 k=0; k<NCARS; k++){
		u8 i = cars[k].y >> 3;
		dot_x[k] = MM_X + pgm_read_byte(&mm_pts[i][0]);
		dot_m[k] = pgm_read_byte(&mm_pts[i][1]);
	}

	/* objects in the order of the row they start on, to keep a list of the
		 ones on each row */
	static u8 order[MAXSPR], act[MAXSPR];
	u8 nact = 0, oi = 0;
	for(u8 i, k=nspr; k--; ){//far ones first: they are nearer the top, so this is mostly in order already
		i = nspr - 1 - k;
		while(i && vtop[order[i-1]] > vtop[k]){ order[i] = order[i-1]; i--; }
		order[i] = k;
	}

	/* turn every row into runs */
	if(online) net_poll();
	u8 ban = 0, shared = 0;
	for(u8 r=SPAN_ROW0; r<ROWS; r++){
		ne = 0;
		u8 was = ban;
		ban = banner_row(r, was);	//the banner instead of the picture
		shared = ban && ban == was && span_rows[r-1] != plain_row;	//the same as the row before
		if(ban)
			;
		else{
			if(row_hw[r] & ROW_CEIL)
				ceil_row(r);
			else if(r >= road_top && row_hw[r])
				(row_hw[r] & ROW_TUN) ? tunnel_road_row(r) : road_row(r);
			else if(r < hor_row){
				u8 up = hor_row - r;	//rows above the horizon
				if(up <= NEAR_ROWS) near_row(up);
				else background_row(r);
			}
			else{
				base_run(GRASS_FAR, 0);
				base_end();
			}
			if(nwin) window_rows(r);
		}
		ovp = ov_a; ov_a[0] = 0; ov_a[1] = TRANSPARENT;
		if(r < HOR && mode < M_SETUP)
			hud_row(r);
		else{ ov_a[2] = W; no = 1; }
		u8 mr = r - MM_Y;	//the minimap's row
		{
			u8 m = 0;
			for(u8 i=0; i<nact; i++)//drop the ones that ended
				if((u8)(r - vtop[act[i]]) < vh[act[i]])
					act[m++] = act[i];
			nact = m;
			for(; oi<nspr && vtop[order[oi]] == r; oi++){//add the ones that start, farthest first
				u8 k = order[oi], i = nact++;
				while(i && act[i-1] < k){ act[i] = act[i-1]; i--; }
				act[i] = k;
			}
			if(!ban){
				u8 i = 0;
				if(ghost_spr != 255 && (r & 1)) while(i < nact && act[i] != ghost_spr) i++;
				else i = nact;
				if(i < nact){//the ghost is only on every other row: seen through, and half the work
					sprites_row(act, i, r);
					sprites_row(act + i + 1, nact - i - 1, r);
				}
				else sprites_row(act, nact, r);
			}
			if(mr < MM_H && mode < M_SETUP)
				minimap_dots(mr);
		}
		if(shared) span_set_row(r, span_rows[r-1]);
		else put_row(r);
	}
	buf_used = ring_used;
	if(buf_used > buf_used_max) buf_used_max = buf_used;
	ring_used = 0;
}

/* ------------------------------------------------------------------ sound */
/* The kernel's music player is off(MUSIC_VSYNC_PROCESS=0), so the demo sets
	 the inline mixer's channels itself: 1 and 2 play engine_wave(the engine
	 and an octave above it), 3 the nearest other car's engine, 4 is noise for
	 gravel off the road */
#define MIX_VOL(ch)	mixer.channels.type.wave[ch].volume
#define MIX_STEP(ch)	mixer.channels.type.wave[ch].step	//8.8 samples per scanline
#define MIX_POS(ch)	mixer.channels.type.wave[ch].position
#define NOISE_VOL	mixer.channels.type.noise.volume
#define NOISE_PARAMS	mixer.channels.type.noise.params	//bit 0: 7/15 bit LFSR, bits 1-6: samples between shifts

u8 gear;		//0-3, shown by the engine's pitch
u16 revs;		//smoothed engine speed, 8.8 of the gear's range

void sound_init(){
	MIX_POS(0) = (const char *)engine_wave;
	MIX_POS(1) = (const char *)engine_wave;
	MIX_POS(2) = (const char *)engine_wave;
	NOISE_PARAMS = (3 << 1) | 1;
}

/* Gears: where each starts and how wide it is, in speed units */
static const u8 gear_lo[4] PROGMEM = { 0, 16, 32, 46 };
static const u16 gear_k[4] PROGMEM = { 65536/20, 65536/20, 65536/20, 65536/26 };	//256 / each gear's width, 8.8	//off the road(top 28) stays in 2nd

static u8 shift_t;	//frames of the throttle lifted for an upshift
SMALL void sound_update(u8 gas, bool off, u8 slide){//slide: how far the car slides(|slip|)
	bool skid = slide >= 0x18;
	s16 sp = speed;
	u8 g0 = gear;
	if(cars[me].manual) gear = cars[me].gear;
	else while(gear < 3 && sp >= pgm_read_byte(&gear_lo[gear+1]) + 2) gear++;	//shift up a little past the next gear's start
	while(!cars[me].manual && gear && sp < pgm_read_byte(&gear_lo[gear]) - 2) gear--;
	s16 in = sp - pgm_read_byte(&gear_lo[gear]);
	if(in < 0) in = 0;
	u16 target = ((u32)in * pgm_read_word(&gear_k[gear])) >> 8;	//0-256 across the gear
	if(target > 288) target = 288;
	if(gas && target < 64) target = 64;	//the engine pulls before the car does
	revs += ((s16)target - (s16)revs) / 4;
	if(mode == M_RACE && race_state == RACE_COUNT && grid_rev[me]) revs = grid_rev[me];	//revving on the grid
	if(gear > g0){ revs = target; shift_t = 6; }	//up: the revs fall at once, the throttle lifted a moment
	else if(gear < g0) revs = target + 48;	//down: a blip of the throttle
	/* firing rate 70-280 Hz: wave frequency 35-140 Hz, step = f * 65536 / 15734 */
	u16 step = 146 + (((u32)revs * 437) >> 8);
	MIX_STEP(0) = step;
	MIX_STEP(1) = step*2 + 5;	//slightly off an octave: a little roughness
	MIX_VOL(0) = gas ? 0x90 : 0x60;
	MIX_VOL(1) = gas ? 0x30 : 0x18;
	if(shift_t){ shift_t--; MIX_VOL(0) = 0x40; MIX_VOL(1) = 0x10; }
	NOISE_VOL = off && sp > 4 ? 0x14 + (sp >> 2) : skid && sp > 16 ? 0x0C + (sp >> 4) : sp >> 4;	//gravel off the road, tyres sliding, a little wind
	if(slide >= 8 && sp > 24 && !off){//the tyres squeal on the road(on the engine's octave channel): about 1.1 kHz, warbling, louder the more it slides
		u8 w = frames & 15;
		MIX_STEP(1) = 4400 + (w < 8 ? w : 15 - w) * 70;
		MIX_VOL(1) = slide > 20 ? 0x60 : slide * 4 + 0x10;
	}
	if(bump){//a crash: a low rumble(slow 15 bit noise), loud and dying away, and the engine choked
		bump--;
		NOISE_PARAMS = 9 << 1;
		NOISE_VOL = bump > 20 ? 0xF0 : bump * 12;
		MIX_VOL(0) >>= 1; MIX_VOL(1) >>= 1;
	}
	else NOISE_PARAMS = (3 << 1) | 1;
}

/* The nearest other car's engine, on channel 3: louder as it comes nearer,
	 and Doppler shifted, up as it closes and down as it goes away(f * 264 /
	 (264 - closing speed): the speed of sound is about 264 speed units; as
	 f * (1 + x + x*x), x = closing / 256, within 1% here, without a divide).
	 Only heard: the race does not see it */
#define HEAR		(24*256)	//heard up to 24 segments away(1/256 segments)
static u16 other_step;
SMALL void other_engine(void){
	const Car *m = &cars[me];
	u8 near = NCARS;
	s16 nd = 0;
	u16 best = HEAR;
	for(u8 k=0; k<NCARS; k++){
		if(k == me) continue;
		s16 d = track_dy(cars[k].y, m->y) * 32 + (s16)(cars[k].y_frac >> 3) - (s16)(m->y_frac >> 3);	//+: ahead
		s16 dx = (s16)(cars[k].x - m->x) * 32;	//across, the same scale
		u16 a = (d < 0 ? -d : d) + ((dx < 0 ? -dx : dx) >> 2);
		if(a < best){ best = a; near = k; nd = d; }
	}
	if(mode == M_RACE){//a beep as each start light comes on, a higher one as they go out
		u16 b = 0;
		if(race_state == RACE_COUNT){ if(race_timer >= 60 && race_timer < 60 + 5*LIGHT_EVERY && (race_timer - 60) % LIGHT_EVERY < 8) b = 1833; }	//440 Hz(step = f * 65536 / 15734)
		else if(race_timer < 12) b = 3666;	//880 Hz
		else if(!m->spin && m->burst > SHIFT_BURST - 3) b = 5500;	//a perfect shift
		if(b){ MIX_STEP(2) = b; MIX_VOL(2) = 0x58; return; }
	}
	if(near == NCARS || mode != M_RACE){ MIX_VOL(2) = 0; return; }
	const Car *o = &cars[near];
	/* its revs, from its speed as for the player's(no gear hold) */
	u8 sp = (o->speed * 13) >> 4, g = 3;
	while(g && sp < pgm_read_byte(&gear_lo[g])) g--;
	u16 rv = ((u32)(sp - pgm_read_byte(&gear_lo[g])) * pgm_read_word(&gear_k[g])) >> 8;
	if(rv > 288) rv = 288;
	if(rv < 48) rv = 48;	//idling
	u16 f = 146 + (((u32)rv * 437) >> 8);
	/* closing speed, along the road: the one behind gains on the one ahead */
	s16 cl = nd < 0 ? (s16)o->speed - (s16)m->speed : (s16)m->speed - (s16)o->speed;
	s16 k = 256 + cl + ((cl * cl) >> 8);	//|cl| <= 64
	f = ((u32)f * (u16)k) >> 8;
	other_step += ((s16)(f - other_step)) / 4;	//glides through the pass, not a jump
	MIX_STEP(2) = other_step;
	u16 t = ((u32)(HEAR - best) * 43) >> 10;	//255 near(HEAR * 43 / 1024 = 258), 0 out of hearing
	if(t > 255) t = 255;
	MIX_VOL(2) = ((u32)(t * t) * 0x70) >> 16;	//falling away as the square
}

/* ------------------------------------------------------------------- play */
/* The road at segment g of the lap, for car.c */
static u8 seg_corner(u8 g){
	return pgm_read_byte(&seg_cnr[g]);
}
uint8_t road_half(uint8_t g){ return pgm_read_byte(&road_hw[g]); }
int8_t road_turn(uint8_t g){ return (s8)pgm_read_byte(&road[seg_corner(g)].tu); }
/* The solid object at the start of segment g on the left(left = 1, + x) or
	 right: how far its middle is from the road's(px, 0: none), its half width
	 at *half. Where add_sprite draws it: rw + pos/2 out */
uint8_t road_obj(uint8_t g, uint8_t left, uint8_t *half){
	const Corner *cp = &road[seg_corner(g)];
	u8 t = pgm_read_byte(left ? &cp->bgl : &cp->bgr);
	if(!t || t >= BG_TUNNEL) return 0;
	u8 h = pgm_read_byte(&bg_types[t].solid);
	if(!h || !due(t, g, g % 3)) return 0;
	*half = h;
	return pgm_read_byte(&road_hw[g]) + (pgm_read_byte(&bg_types[t].pos) >> 1);
}
int16_t road_pitch(uint8_t g){ u8 c = seg_corner(g); return corner_pi(c) + DPI(c) * (s16)(g - SUMCT(c)); }

/* ------------------------------------------------------------------- race
	The race itself(sim_frame) only depends on the players' inputs and the seed:
	online, both consoles run it the same */

/* Car k's setup, as a word: 3 bits each of grip, acceleration and top speed,
	 then the gearbox. One that spends too much is ignored(it came from the
	 other console) */
static SMALL void car_setup(u8 k, u16 v){
	u8 g = v & 7, a = (v >> 3) & 7, t = (v >> 6) & 7;
	if(g > LEVEL_MAX || a > LEVEL_MAX || t > LEVEL_MAX || g + a + t > SETUP_POINTS + cup_extra) return;
	Car *c = &cars[k];
	c->grip = g; c->accel = a; c->top = t; c->manual = (v >> 9) & 1;
}

/* The grid: two by two behind the line, the players at the back */
SMALL void race_start(u16 seed){
	_Static_assert((NCARS & (NCARS - 1)) == 0, "the dots' loop");
	for(u8 k=0; k<NCARS; k++){
		u8 g = k < nhumans ? NCARS - nhumans + k : k - nhumans;
		car_init(&cars[k], XC + ((g & 1) ? -10 : 10), TRACK_PX - 10 - g*14);
		if(k >= nhumans){
			ai_init(&ais[k-1], k - 1);
			car_setup(k, pgm_read_word(&ai_setup[k-1]));
			if(cup){ cars[k].top += cup - 1; cars[k].accel += cup - 1; }	//(at most 7 and 6)
		}
		finish_place[k] = 0; react[k] = 0;
		lap_t0[k] = best_lap[k] = race_time[k] = 0;
	}
	race_clock = 0; lap_show = 0; bump = 0; rec_new = 0;
	go_at = GO_MIN + ((u8)(seed ^ (seed >> 5) ^ (seed >> 10)) & 63);
	ai_seed(seed);
	race_state = RACE_COUNT;
	grid_rev[0] = grid_rev[1] = 0;
	gh_n = 0;
	race_timer = 0;
	nfinished = 0;
	frame8 = 0;
}

static SMALL u16 my_setup(){ return rec.set[0] | rec.set[1] << 3 | (u16)rec.set[2] << 6 | (u16)rec.set[3] << 9; }

/* Slipstream, every 8 frames: a car close behind another(up to 9 segments)
	 and in line with it gains a unit of top speed at a time, and loses them
	 the same way once out of it: enough to pull out and pass */
static SMALL void drafts(){
	for(u8 k=0; k<NCARS; k++){
		Car *c = &cars[k];
		bool tow = false;
		for(u8 o=0; o<NCARS; o++){
			if(o == k) continue;
			s16 d = track_dy(cars[o].y, c->y), dx = (s16)(cars[o].x - c->x);
			if(d > 8 && d < 72 && dx > -8 && dx < 8 && cars[o].speed > 36) tow = true;
		}
		if(tow){ if(c->draft < DRAFT_MAX) c->draft++; }
		else if(c->draft) c->draft--;
	}
}

/* One frame of the race: the players' inputs(IN_ bits) for cars 0.. */
SMALL void sim_frame(const u8 *in_humans){
	frame8++;
	u8 in[NCARS];
	s16 lead = -32768;	//the computer drivers keep up with the leading player
	for(u8 k=0; k<nhumans; k++){
		in[k] = cars[k].done ? 0 : in_humans[k];	//over the line: coast
		s16 v = car_progress(&cars[k]);
		if(v > lead) lead = v;
	}
	if(race_state == RACE_COUNT){//held on the grid(the drivers wait too: their stuck timer would put them on the line)
		if(race_timer >= LAUNCH_FROM) for(u8 k=0; k<nhumans; k++){
			u8 v = grid_rev[k];
			if(in[k] & IN_THROTTLE) v = v > 255 - REV_UP ? 255 : v + REV_UP;
			else v = v < REV_DOWN ? 0 : v - REV_DOWN;
			grid_rev[k] = v;
		}
		if(++race_timer >= go_at){ race_state = RACE_ON; race_timer = 0; }
		return;
	}
	for(u8 k=nhumans; k<NCARS; k++)
		in[k] = ai_drive(&ais[k-1], cars, k, NCARS, lead);
	if(race_timer < 255) race_timer++;
	if(race_clock < 65535) race_clock++;
	for(u8 k=0; k<NCARS; k++)
		if(k >= nhumans){ if(race_clock < 8 + 6*k) in[k] = 0; }	//the drivers react in 0.2-0.4 s
		else{
			if(!react[k] && (in[k] & IN_THROTTLE)){
				react[k] = race_clock < 255 ? race_clock : 255;
				if(react[k] > JUMP && grid_rev[k] >= REV_GOOD){ cars[k].burst = LAUNCH_BURST; cars[k].spin = grid_rev[k] >= REV_SPIN; }
			}
			if(react[k] && react[k] <= JUMP && race_clock < JUMP_WAIT) in[k] &= ~IN_THROTTLE;
		}
	if(!(frame8 & 7)) drafts();
	for(u8 k=0; k<NCARS; k++){
		u8 was = cars[k].lap;
		s16 dh = car_update(&cars[k], in[k], frame8);
		if(cars[k].lap > was && was && !cars[k].done){//over the line: a lap done(not back over it after reversing: under 10 s)
			u16 t = race_clock - lap_t0[k];
			if(t >= 600){
				bool best = !best_lap[k] || t < best_lap[k];
				if(best) best_lap[k] = t;
				lap_t0[k] = race_clock;
				if(k == me){
					if(gh_n && (!gh_time || t < gh_time)){ gh_time = t; gh_len = gh_n; gh_slot ^= 1; }	//the new ghost
					gh_n = 0;
					last_lap = t; lap_show = 180; lap_best = best && was > 1;
					if(!cup_extra && (!rec.lap || t < rec.lap)){ rec.lap = t; rec_new |= 1; rec_left = sizeof rec; }
				}
			}
		}
		if(k == me){ hills_x -= dh; far_x -= dh / 2; }	//the hills slide as the road turns, the mountains behind them slower(only shown)
		if(cars[k].lap > NLAPS && !cars[k].done){
			cars[k].done = 1;
			finish_place[k] = ++nfinished;
			race_time[k] = race_clock;
			if(k == me && !cup_extra && (!rec.race || race_clock < rec.race)){ rec.race = race_clock; rec_new |= 2; rec_left = sizeof rec; }
		}
	}
	u8 hit = cars_collide(cars, NCARS, me);	//only the player's own contacts are felt
	if(cars[me].hard_hit) bump = 30;
	else if(hit > 16 && bump < 14) bump = 14;
	{//record the lap for the ghost
		const Car *c = &cars[me];
		u16 t = race_clock - lap_t0[me];
		if(gh_ok && !online && !c->done && !(t & 3) && (t >>= 2) < GHOST_MAX){
			SpiRamWriteU32(0, GHOST_AT(gh_slot ^ 1, t), c->y | (u32)(u8)(c->x - XC + 128) << 16 | (u32)c->heading << 24);
			gh_n = t + 1;
		}
	}
}

/* Where the ghost is in this picture: between two samples. Not over the
	 player's own car, where it would only be in the way */
static SMALL void ghost_place(){
	gh_on = 0;
	const Car *c = &cars[me];
	u16 t = race_clock - lap_t0[me], i = t >> 2;
	if(gh_off || pic_late || online || race_state != RACE_ON || c->done || !gh_time || i + 1 >= gh_len) return;
	u32 a = SpiRamReadU32(0, GHOST_AT(gh_slot, i)), b = SpiRamReadU32(0, GHOST_AT(gh_slot, i + 1));
	u8 f = t & 3, xa = a >> 16;
	s16 xd = (s16)(u8)(b >> 16) - xa;
	gh_x = XC - 128 + xa + ((xd * f) >> 2);
	gh_h = a >> 24;
	s16 y = (u16)a * 4 + track_dy((u16)b, (u16)a) * f;
	if(y >= (s16)TRACK_PX * 4) y -= TRACK_PX * 4;
	if(y < 0) y += TRACK_PX * 4;
	gh_y = y;
	s16 dy = track_dy(gh_y >> 2, c->y), dx = gh_x - c->x;
	if(dy < 10 && dx < 12 && dx > -12) return;
	gh_on = 1;
}

/* places: finished cars in the order they finished, then by distance */
static u8 place_of(u8 k){
	if(cars[k].done) return finish_place[k];
	u8 p = 1 + nfinished;
	s16 d = car_progress(&cars[k]);
	for(u8 o=0; o<NCARS; o++)
		if(o != k && !cars[o].done && car_progress(&cars[o]) > d) p++;
	return p;
}

/* After each frame: the camera, the sound and the text */
static void strip_hud(u8 place, u8 lap, const Car *c);
static void fmt_time(char *o, u16 t);
static void strip_put(u8 col, const char *t);
static void strip_num(u8 col, u16 v, u8 n);
static void strip_time(u8 col, u16 t);
SMALL void present(bool gas, bool last){
	/* the camera: CAM_BACK behind the player's car, down the road */
	const Car *c = &cars[me];
	u16 p = c->y * 32 + (c->y_frac >> 3);	//1/256 segments
	p = p >= CAM_BACK ? p - CAM_BACK : p + (u16)TRACK_LEN*256 - CAM_BACK;
	u8 g = p >> 8;
	cam_y = p >> 5;
	cam_cnr = seg_corner(g);
	cam_seg = g - SUMCT(cam_cnr);
	cam_z = p & 255;
	cam_x = (s16)((XC - c->x) * 32) - (c->x_frac >> 3);
	if(bump)//shaken: side to side every 2 frames, dying away(up to 2 px of road, more close up)
		cam_x += ((frames & 2) ? 1 : -1) * (s16)(bump * 2);
	{/* the pitch: toward the change in speed(1/256 a step: about +20 flat
		 out, -60 braking hard), a jolt on the kerbs and grass, a jump in a crash */
		u16 v = (c->speed << 8) | c->speed_frac;
		s16 t = mode == M_RACE ? (s16)(v - last_v) : 0;
		last_v = v;
		if(t > 32) t = 32;
		if(t < -48) t = -48;
		pitch += (t - pitch) >> 3;
		s16 j = 0;
		if(bump) j = bump;
		else if(c->speed > 8 && (c->surf_left | c->surf_right)) j = 6 + (c->speed >> 3);
		if(frames & 2) j = -j;
		hor16 = HOR*16 + pitch + j;
		hor_row = (hor16 + 8) >> 4;
	}
	/* the engine and gravel sounds go by the old speed scale(0-64) */
	speed = (c->speed * 13) >> 4;
	sound_update(gas && mode == M_RACE, c->surf_left == SURF_GRASS || c->surf_right == SURF_GRASS, c->slip < 0 ? -c->slip : c->slip);
	other_engine();

	if(banner_timer && !--banner_timer) banner[0] = banner[1] = 0;
	if(mode == M_MENU && !banner[0]){ banner[0] = PSTR("B: RACE"); banner[1] = PSTR("Y: CUP"); banner[2] = PSTR("A: UZENET"); ban_ram = 0; }
	if(mode != M_MENU) banner[2] = 0;
	if(mode != M_RACE){
		hap_want = HAP_OFF; gh_on = 0;
		if(!last) return;
		text_mid[0] = 0;
		memset(strip_text, 0, STRIP_COLS);
		if(rec.lap){//the records
			strip_put(6, PSTR("LAP"));
			strip_time(10, rec.lap);
			if(rec.race){ strip_num(20, NLAPS, 1); strip_put(22, PSTR("LAP")); strip_time(26, rec.race); }
		}
		return;
	}
	if(lap_show) lap_show--;
	if(react[me] && react[me] <= JUMP && race_clock == JUMP + 1){
		banner[0] = PSTR("JUMP START"); banner[1] = PSTR("WAIT"); banner_timer = JUMP_WAIT - JUMP; ban_ram = 0;
	}
	{//rumble: both motors in a hard crash, the big one as it dies away, the small one on the kerbs and grass
		u8 h = HAP_OFF;
		if(bump) h = bump > 20 ? HAP_BOTH : HAP_LARGE;
		else if(!c->done && race_state == RACE_ON && c->speed > 8
			&& (c->surf_left != SURF_ROAD || c->surf_right != SURF_ROAD)) h = HAP_SMALL;
		hap_want = h;
	}
	if(c->done && !banner_timer){//over the line: place and time, then the best lap and how to leave in turn
		char *b0 = ban_buf[0], *b1 = ban_buf[1];
		b0[0] = 'P'; b0[1] = '0' + finish_place[me]; b0[2] = ' '; b0[3] = ' ';
		fmt_time(&b0[4], race_time[me]); b0[10] = 0;
		banner[0] = b0;
		if(frames & 128){ banner[1] = online ? PSTR("START: LEAVE") : cup ? PSTR("START: NEXT") : PSTR("START: MENU"); ban_ram = 1; }
		else{
			if(rec_new && (frames & 64)) memcpy_P(b1, PSTR("NEW RECORD"), 11);
			else{ memcpy_P(b1, PSTR("BEST "), 5); fmt_time(&b1[5], best_lap[me]); b1[11] = 0; }
			banner[1] = b1; ban_ram = 3;
		}
	}
	if(!last) return;	//the text is only for the picture's last step
	ghost_place();
	text_mid[0] = 0;
	memset(strip_text, 0, STRIP_COLS);
	u8 lap = c->lap < 1 ? 1 : c->lap > NLAPS ? NLAPS : c->lap;
	strip_hud(place_of(me), lap, c);
	lights = 0;
	if(race_state == RACE_COUNT){
		lights = 1;
		if(race_timer >= 60) lights = 2 + (race_timer - 60) / LIGHT_EVERY;	//all 5 lit: 6 and up
	}
	else if(c->done){
		if(frames & 16){ text_mid[0] = 'P'; text_mid[1] = '0' + finish_place[me]; }
	}
	else if(race_timer < 60){ text_mid[0] = 'G'; text_mid[1] = 'O'; }
}

/* m:ss.t of t frames, in 6 characters(no 0 at the end) */
static __attribute__((noinline)) void fmt_time(char *o, u16 t){
	u16 d = t / 6;	//tenths
	u8 m = d / 600; d -= (u16)m * 600;
	u8 s = d / 10, f = d - s * 10;
	o[0] = '0' + (m > 9 ? 9 : m); o[1] = ':'; o[2] = '0' + s / 10; o[3] = '0' + s % 10; o[4] = '.'; o[5] = '0' + f;
}

/* The strip: P1 L2/4 1:23.4 123kmh 11500rpm [rev bar] gear3. The time is
	 this lap's, held for 3 s on the one just done(blinking: a new best), and
	 the whole race's once over the line */
static SMALL void strip_put(u8 col, const char *t){//a string in flash
	for(char ch; (ch = pgm_read_byte(t)); t++, col++)
		strip_text[col] = pgm_read_byte(&strip_ascii[ch - 32]);
}
static __attribute__((noinline)) void strip_num(u8 col, u16 v, u8 n){//v right-aligned in n columns
	do{
		strip_text[col + --n] = pgm_read_byte(&strip_ascii[v % 10 + '0' - 32]);
		v /= 10;
	}while(v && n);
}
static SMALL void strip_time(u8 col, u16 t){
	char o[6];
	fmt_time(o, t);
	for(u8 k=0; k<6; k++) strip_text[col + k] = pgm_read_byte(&strip_ascii[o[k] - 32]);
}
static SMALL void strip_hud(u8 place, u8 lap, const Car *c){
	strip_put(1, PSTR("P"));
	strip_num(2, place, 1);
	strip_put(4, PSTR("L /"));
	strip_num(5, lap, 1);
	strip_num(7, NLAPS, 1);
	{
		u16 t = race_state != RACE_ON ? 0 : c->done ? race_time[me] : lap_show ? last_lap : race_clock - lap_t0[me];
		u8 rt = react[me];
		if(rt > JUMP && race_clock < 180 && race_state == RACE_ON){//the start: how fast the throttle came down, 1/100 s
			strip_put(9, PSTR("R  ."));
			u16 h = ((u16)rt - 1) * 5 / 3;
			strip_num(11, h / 100, 1);
			strip_num(13, h % 100 + 100, 2);
		}
		else if(!(lap_show && lap_best && (frames & 16) && !c->done))
			strip_time(9, t);
	}
	strip_num(16, ((u16)c->speed * 75 + (((u16)c->speed_frac * 75) >> 8)) >> 4, 3);	//300 at top speed
	strip_put(19, PSTR("kmh"));
	u16 rpm = 4000 + revs * 42;	//revs: 256 at the top of a gear
	if(c->burst) strip_put(23, c->spin ? PSTR("SPIN") : race_clock < 180 && react[me] + 2*LAUNCH_BURST + 1 >= race_clock ? PSTR("LAUNCH") : PSTR("PERFECT"));
	else{
		strip_num(23, rpm / 100 * 100, 5);
		strip_put(28, PSTR("rpm"));
	}
	if(c->dmg) strip_put(39, c->dmg > 1 ? PSTR("*") : PSTR("+"));	//damaged
	u8 lit = revs >= 256 ? (c->manual && (frames & 4) ? 0 : 4) : (u8)((revs * 4) >> 8);	//a rev bar: green, green, yellow, red
	for(u8 k=0; k<4; k++)
		strip_text[32 + k] = pgm_read_byte(&strip_ascii[(k >= lit ? '_' : k < 2 ? '=' : k < 3 ? '+' : '*') - 32]);
	strip_put(37, c->manual ? PSTR("M") : PSTR("g"));
	if(c->draft) strip_put(22, c->draft > 3 ? PSTR("=") : PSTR("+"));	//in a slipstream
	strip_num(38, gear + 1, 1);
}

static SMALL void show(PGM_P a, PGM_P b, u8 frames_shown){
	banner[2] = 0;
	banner[0] = a; banner[1] = b; banner_timer = frames_shown; ban_ram = 0;
}

#include "network/roaddemo_net.inc"

static SMALL void to_menu(){
	mode = M_MENU;
	me = 0; nhumans = 1;
	cup = cup_extra = 0;
	while(set_left() > SETUP_POINTS){//a cup's extra points go back
		u8 k = 0;
		if(rec.set[1] > rec.set[k]) k = 1;
		if(rec.set[2] > rec.set[k]) k = 2;
		rec.set[k]--;
	}
	race_start(1);	//the grid behind the menu(present() shows its text)
	banner[0] = 0;
}

static SMALL void leave_online(PGM_P why){
	u8 st = net.has_status;
	net_end();
	to_menu();
	if(st){
		banner[0] = ban_buf[0]; banner[1] = ban_buf[1]; banner[2] = 0;
		ban_ram = 3; banner_timer = 180;
	}else if(why) show(why, PSTR(""), 150);
}

/* Frames since the last build: the game runs at 60 a second, the picture as
	 fast as it can be built */
/* The pads at every vsync(the kernel reads them there), so each of a
	 picture's game steps gets its own frame's buttons: 60 a second, not
	 the picture's 30 */
static u16 pad_ring[4];
static u8 pad_w, pad_r;
/* Rumble, over UzeBus on the pad lines(as the Uzebox keyboard talks): a
	 start condition, then one byte 0b01iiiMm0, bus id iii(0) and the motors
	 Mm(HAP_*). Sent from the vsync callback, after the kernel has read the
	 pads, and only when the motors change(or every half second while on, in
	 case one was missed). Ordinary pads ignore it; CUzeBox passes it to a
	 host gamepad's rumble */
static u8 hap_sent = 0xFF, hap_age;
#define HAP_WAIT() asm volatile("lpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\t")	//about 1 us
static SMALL void hap_send(u8 b){
	JOYPAD_OUT_PORT &= ~_BV(JOYPAD_CLOCK_PIN);	//start: latch up with the clock down,
	JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
	HAP_WAIT();
	JOYPAD_OUT_PORT = (JOYPAD_OUT_PORT & ~_BV(JOYPAD_LATCH_PIN)) | _BV(JOYPAD_CLOCK_PIN);	//then the clock up with the latch down, in one write
	HAP_WAIT();
	for(u8 i=0; i<8; i++, b <<= 1){//each bit on the latch line, taken as the clock falls
		if(b & 0x80) JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
		else JOYPAD_OUT_PORT &= ~_BV(JOYPAD_LATCH_PIN);
		HAP_WAIT();
		JOYPAD_OUT_PORT &= ~_BV(JOYPAD_CLOCK_PIN);
		HAP_WAIT();
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
	}
	JOYPAD_OUT_PORT &= ~(_BV(JOYPAD_LATCH_PIN) | _BV(JOYPAD_CLOCK_PIN));	//both lines down,
	HAP_WAIT();
	JOYPAD_OUT_PORT &= ~_BV(JOYPAD_LATCH_PIN);	//held there(the session ends),
	HAP_WAIT();
	JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);	//then idle, as the kernel leaves them
}

static SMALL void pad_sample(){
	if(hap_want != hap_sent || (hap_want && !(++hap_age & 31))){
		hap_send(0x40 | (hap_want << 1));
		hap_sent = hap_want; hap_age = 0;
	}
	pad_ring[pad_w & 3] = ReadJoypad(0);
	pad_w++;
}
static u16 pad_next(){//the oldest sample not used yet(or the newest again)
	if((u8)(pad_w - pad_r) > 4) pad_r = pad_w - 4;
	return pad_ring[(pad_r != pad_w ? pad_r++ : pad_w - 1) & 3];
}

/* The records' block, read at the start. Version 0 or another's: none yet */
static SMALL void rec_load(){
	u8 free = 0, *q = (u8 *)&rec;
	if(!EepromBlockExists(REC_ID, &rec_addr, &free)){
		for(u8 i=0; i<sizeof rec; i++) q[i] = ReadEeprom(rec_addr + i);
		if(rec.version != REC_VERSION) rec.lap = rec.race = 0;
	}
	else rec_addr = (u16)free * EEPROM_BLOCK_SIZE;
	gh_ok = SpiRamInit();
	rec.id = REC_ID; rec.version = REC_VERSION;
	if(rec.set[0] > LEVEL_MAX || rec.set[1] > LEVEL_MAX || rec.set[2] > LEVEL_MAX || rec.set[3] > 1 || set_left() > SETUP_POINTS
		|| !(rec.set[0] | rec.set[1] | rec.set[2])){
		rec.set[0] = rec.set[1] = rec.set[2] = LEVEL_MID; rec.set[3] = 0;
	}
}
/* One byte a picture(it takes 3.4 ms, in the background), the ID last: a
	 new block only counts once all of it is there */
static SMALL void rec_write(){
	if(!rec_left) return;
	rec_left--;
	u8 v = ((u8 *)&rec)[rec_left];
	if(rec_addr && ReadEeprom(rec_addr + rec_left) != v) WriteEeprom(rec_addr + rec_left, v);
}

/* The setup screen: Up/Down choose a line, Left/Right change it. Returns
	 the button that ends it */
static SMALL void setup_pad(u16 tap){
	if((tap & BTN_DOWN) && set_sel < 3) set_sel++;
	if((tap & BTN_UP) && set_sel) set_sel--;
	if(!(tap & (BTN_LEFT | BTN_RIGHT))) return;
	u8 *v = &rec.set[set_sel];
	if(set_sel == 3) *v ^= 1;
	else if(tap & BTN_LEFT){ if(*v) --*v; }
	else if(*v < LEVEL_MAX && set_left()) ++*v;
}

static const u8 place_pts[NCARS + 1] PROGMEM = { 0, 5, 3, 2, 1 };	//by place
SMALL void play(u8 steps){
	static u16 last_pad;
	static u8 leave_confirm;	//online: frames left to press START again
	if(net_reset_pending && !online) net_reset_pending -= net_reset_pending < steps ? net_reset_pending : steps;
	for(; steps; steps--){
		u16 pad = pad_next(), tap = pad & ~last_pad;
		last_pad = pad;
		u8 in = ((pad & BTN_LEFT) ? IN_LEFT : 0) | ((pad & BTN_RIGHT) ? IN_RIGHT : 0) | ((pad & (BTN_B | BTN_UP)) ? IN_THROTTLE : 0)
			| ((tap & BTN_SR) ? IN_GEAR_UP : 0) | ((tap & BTN_SL) ? IN_GEAR_DOWN : 0);
		if(mode == M_MENU){
			if(tap & (BTN_B | BTN_A | BTN_Y)){
				set_net = (tap & BTN_A) != 0;
				if(tap & BTN_Y){ cup = 1; memset(cup_pts, 0, sizeof cup_pts); }
				banner[0] = 0;
				mode = M_SETUP;
			}
		}else if(mode == M_SETUP){
			if((tap & BTN_START) || ((tap & BTN_Y) && cup < 2)) to_menu();
			else if(!(tap & BTN_B)) setup_pad(tap);
			else if(!set_net){
				rec_left = sizeof rec;	//keep the setup
				race_start(GetVsyncCounter());
				car_setup(0, my_setup());
				mode = M_RACE;
			}else if(!net_reset_pending){
				rec_left = sizeof rec;
				net_begin();
				mode = M_LOBBY;
				show(PSTR("UZENET"), PSTR("WAITING"), 0);
			}
		}else if(mode == M_LOBBY){
			if(tap & (BTN_B | BTN_START)){ net.quit = 1; leave_online(0); }
			else if(net.failed) leave_online(PSTR("NO CONNECTION"));
			else if(net_in_room()){
				u16 seed;
				s16 seat = net_room(&seed);
				if(seat < 0){ leave_online(PSTR("WRONG ROOM")); continue; }
				me = seat; nhumans = 2;
				race_start(seed);
				mode = M_RACE;
				show(PSTR("FOUND A"), PSTR("PLAYER"), 120);
			}
		}else if(mode == M_TABLE){
			if(!(tap & BTN_B)) ;
			else if(cup == CUP_RACES) to_menu();
			else{ cup++; mode = M_SETUP; }
		}else if(!online){
			if(leave_confirm && !--leave_confirm) banner[0] = 0;
			if(tap & BTN_SELECT) gh_off ^= 1;
			if(tap & BTN_START){
				if(cup && cars[0].done){//the cars still racing count as they are
					for(u8 k=0; k<NCARS; k++) cup_pts[k] += pgm_read_byte(&(place_pts[place_of(k)]));
					if(finish_place[0] < 3) cup_extra++;
					banner[0] = 0;
					mode = M_TABLE;
					continue;
				}
				if(!cup || leave_confirm){ leave_confirm = 0; to_menu(); continue; }
				leave_confirm = 90; show(PSTR("START AGAIN"), PSTR("TO LEAVE"), 90);
			}
			sim_frame(&in);
		}else{
			if(leave_confirm && !--leave_confirm) banner[0] = 0;
			if(tap & BTN_START){
				if(leave_confirm) net.quit = 1;
				else{ leave_confirm = 90; show(PSTR("START AGAIN"), PSTR("TO LEAVE"), 90); }
			}
			if(net.failed){ leave_online(net.quit ? 0 : PSTR("LINK LOST")); continue; }
			if(!net_ready()){	//waiting for the other player: the race stops
				/* keep the UART busy until the step comes or this frame ends:
					 once a picture, the round trips would take a few frames more */
				u8 v = GetVsyncCounter();
				do net_poll(); while(!net.failed && !net_ready() && (u8)GetVsyncCounter() == v);
				if(net.failed || !net.left) break;
			}
			if(!net.left || net.left == NET_STEP){//a new step
				if(net_left_game()){ net_linger(); leave_online(PSTR("PLAYER LEFT")); continue; }
			}
			u8 both[2];
			net_frame(in, both);
			sim_frame(both);
		}
		present(in & IN_THROTTLE, steps == 1);
	}
	if(online) net_poll();
}

#include "uzenet/uzenet_rom_identity.h"
/* Lets Uzenet's ROM catalog check which program and build this is. Raise the
	 build for each release published there */
UZENET_ROM_IDENTITY_DEFINE(rom_identity, "ROADDEM1", 14);

extern u8 __bss_end;
SMALL int main(){
	UZENET_ROM_IDENTITY_KEEP(rom_identity);
	/* mark the free RAM, to see how deep the stack goes(tests/) */
	for(u8 *q = &__bss_end; q < (u8 *)SP - 32; q++) *q = 0xA5;
	sound_init();
	rec_load();
	SetUserPostVsyncCallback(pad_sample);
	to_menu();
	present(false, true);
	/* A fixed 30 pictures a second: each takes 2 frames(the game steps twice
		 at 60 a second), started just after a vsync. One that runs over starts
		 the next late, and the game catches up with more steps */
	u16 last = GetVsyncCounter();
	while(1){
		u16 now = GetVsyncCounter();
		u8 steps = now - last;	//frames since the last picture
		if(steps > 4) steps = 4;
		last = now;
		play(steps);
		rec_write();
		if(mode != M_LOBBY || lobby_dirty){
			lobby_dirty = 0;
			u16 f0 = GetVsyncCounter();
			build_frame();
			u8 vs = GetVsyncCounter() - f0;	//vsyncs this build took
			late_frames += vs;
			if(vs > build_vs_max) build_vs_max = vs;
			frames++;
		}
		u8 d = GetVsyncCounter() - now;
		pic_late = d >= 2;
		if(pic_late) overruns++;
		else if(d == 1 && sync_pulse < slack_min) slack_min = sync_pulse;	//lines left in the second frame
		while((u16)(GetVsyncCounter() - now) < 2) if(online) net_poll();
	}
}
