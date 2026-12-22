/*
	Firefighting game for the Atari 8-bit
	Bill Kendrick <bill@newbreedsoftware.com>
	http://www.newbreedsoftware.com/firefighter/
	2023-08-13 - 2023-09-25

	Ported to Uzebox by Lee Weber (D3thAdd3r) 12/29/2024

	The room is simulated in grid[], one shape per 12x16 object. Nothing draws
	directly: render() compares grid[] with what is on screen(shown[]) and only
	updates the objects that changed.
*/

#include "FireFighter.h"
#include "data/graphics.inc"
#include "data/title.inc"
#include "data/levels.inc"
#include "data/patches.inc"

/* The X & Y deltas for the 8 directions (clockwise, starting up / north) */
const s8 dir_x[8] PROGMEM = {  0,  1, 1, 1, 0, -1, -1, -1 };
const s8 dir_y[8] PROGMEM = { -1, -1, 0, 1, 1,  1,  0, -1 };
#define DX(d) ((s8)pgm_read_byte(&dir_x[(d)]))
#define DY(d) ((s8)pgm_read_byte(&dir_y[(d)]))

/* Level text characters, and the shapes they stand for */
//The level file symbols, in the order of level_shapes[]. Read from here by tools/make_assets.py
//(the game itself only has the shapes)
#define level_chars "#EeDACcxO,;*{}[]|-=:+"
const u8 level_shapes[] PROGMEM = {
	WALL, EXIT1, EXIT2, DOOR, AX, CRATE, CRATE_BROKEN, CIVILIAN, OIL,
	FIRE_SM, FIRE_MD, FIRE_LG,
	PIPE_DOWN_RIGHT, PIPE_DOWN_LEFT, PIPE_UP_RIGHT, PIPE_UP_LEFT,
	PIPE_UP_DOWN, PIPE_LEFT_RIGHT, PIPE_BROKEN_LEFT_RIGHT, PIPE_BROKEN_UP_DOWN,
	VALVE_OPEN
};

u8 grid[LEVEL_SPAN];//current state of the room
u8 shown[LEVEL_SPAN];//object currently drawn at each spot
u8 outside[(LEVEL_SPAN+7)/8];//bit set: an empty spot outside the building, drawn black instead of floor
#define is_wallish(s)		((s) == WALL || (s) == EXIT1 || (s) == EXIT2 || (s) == DOOR)
#define is_outside(i)		(outside[(i)>>3] & (1<<((i)&7)))
#define shape_at(x, y)		(grid[(u8)(y)*LEVEL_W + (u8)(x)])
#define set_shape(x, y, s)	(grid[(u8)(y)*LEVEL_W + (u8)(x)] = (s))
#define is_water(s)		((s) >= WATER && (s) < WATER+32)
#define is_civilian(s)		((s) == CIVILIAN || (s) == CIVILIAN_MOVED)
#define is_fire(s)		((s) >= FIRE_SM && (s) <= FIRE_LG)
#define is_leak(s)		((s) >= GASLEAK_UP && (s) <= GASLEAK_LEFT)

volatile u16 latched[2];//buttons seen by LatchPads() since the last UpdatePads()
u16 pad[2], oldpad[2];
u16 held[2];//buttons down at any point during the last game step(so quick taps are not lost)
u16 tapped;//buttons newly pressed on either pad during the last game step

u16 rng = 0xACE1;

u32 score, bonus;
u8 bonus_tick;
u8 level, start_at_level = 1;
u8 num_players;//1, or 2 with a firefighter for each pad
u8 game_over;

u8 civilians_remaining, civilians_died, civilian_death_grace;
u8 open_valves;

u8 have_ax, exiting;//the ax is shared by both players
/* The player being moved: load_player() copies one in, save_player() back */
u8 cur, ply_x, ply_y, toggling_valve;
u8 ply_dir;//the way he faces: 0 left, 1 right, 2 up, 3 down(the order of the FIREFIGHTER_ shapes)
typedef struct{ u8 x, y, dir, toggling_valve; } Player;
Player players[2];
#define ply_shape()	((cur ? FIREFIGHTER2_LEFT : FIREFIGHTER_LEFT) + ply_dir)

u8 heat;//how fast fire grows and spreads, and how often it flares up: rises with the level, more for 2 players
u8 exploding, dying;//effect counters
u8 spraying;//spray noise is playing
u8 tick;
u16 next_step;//vsync count when the next game step is due
u8 online;//a Uzenet game: see network/firefighter_net.inc
u8 leave_confirm;//online: steps left to press START again to leave
void net_poll();

struct EepromBlockStruct score_block;
#define high_scores ((HighScore*)score_block.data)


/* ---------------------------------------------------------------- helpers */

u8 rnd(){//xorshift. The kernel LFSR moves 1 bit per call, too correlated for neighboring cells
	rng ^= rng << 7;
	rng ^= rng >> 9;
	rng ^= rng << 8;
	return rng >> 8;
}

u8 in_room(s8 x, s8 y){
	return x >= 0 && y >= 0 && x < LEVEL_W && y < LEVEL_H;
}

void load_player(u8 p){
	cur = p;
	ply_x = players[p].x;
	ply_y = players[p].y;
	ply_dir = players[p].dir;
	toggling_valve = players[p].toggling_valve;
}

void save_player(){
	players[cur].x = ply_x;
	players[cur].y = ply_y;
	players[cur].dir = ply_dir;
	players[cur].toggling_valve = toggling_valve;
}

/* Distance(in moves) from x,y to the nearest firefighter, and the way to him */
u8 nearest_player(u8 x, u8 y, s8 *to_x, s8 *to_y){
	u8 best = 255;
	for(u8 p=0; p<num_players; p++){
		s8 dx = players[p].x - x, dy = players[p].y - y;
		u8 far = max(abs(dx), abs(dy));
		if(far < best){
			best = far;
			*to_x = dx;
			*to_y = dy;
		}
	}
	return best;
}

void LatchPads(){//vsync callback: a busy game step can span several frames, don't miss quick taps
	latched[0] |= ReadJoypad(0);
	latched[1] |= ReadJoypad(1);
}

void UpdatePads(){//call right after WaitVsync(), so the callback can't interrupt it
	for(u8 i=0; i<2; i++){
		oldpad[i] = pad[i];
		pad[i] = latched[i];
		latched[i] = 0;
	}
}

u16 Pressed(){//newly pressed on either pad
	return (pad[0] & ~oldpad[0]) | (pad[1] & ~oldpad[1]);
}

void WaitFrames(u8 frames){
	while(frames--){
		WaitVsync(1);
		UpdatePads();
		if(online)//both consoles must get the same random numbers, frames don't stir them
			net_poll();
		else
			rnd();
	}
}

void wait_button(){
	do WaitFrames(1); while(!(Pressed() & (PAD_FIRE|BTN_START)));
}

void draw_number(u32 val, u8 digits, u8 x, u8 y){
	x += digits;
	while(digits--){
		SetFont(--x, y, (val%10) + CHAR_ZERO);
		val /= 10;
	}
}

void print_centered(u8 y, const char *s){
	Print((VRAM_TILES_H - strlen_P(s))/2, y, s);
}

void clear_message(){
	for(u8 x=MSG_X; x<MSG_X+MSG_W; x++)
		SetFont(x, MSG_ROW, 0);
}

u8 message(const char *s){//returns the column it starts at
	u8 x = MSG_X + (MSG_W - strlen_P(s))/2;
	clear_message();
	Print(x, MSG_ROW, s);
	return x;
}

void blink_message(const char *s){
	for(u8 i=0; i<3; i++){
		clear_message();
		WaitFrames(6);
		message(s);
		WaitFrames(12);
	}
}

void sfx(u8 patch){
	TriggerFx(patch, 0xD0, true);
}

void quiet(){
	TriggerFx(SFX_HUSH, 1, true);
	spraying = 0;
}

void end_effects(){
	exploding = dying = 0;
	SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
	DDRC = 0xFF;
}

#ifdef TIMING_TEST//build with -DTIMING_TEST to check that redrawing fits between pictures
extern volatile u8 sync_pulse, sync_phase;
u16 renders, late_renders;
u8 render_lines_max;//lines used after the end of the picture(about 54 are free with 26 rows)
u16 t_frame;

void timing_start(){
	t_frame = GetVsyncCounter();
}

/* The picture ends with sync_pulse at 17. It then counts down to 0, the counter
	 goes up during 9 lines of vertical sync(sync_phase 0, sync_pulse 18 to 0), and
	 the next picture starts with sync_pulse at 253-28 */
void timing_end(){
	u16 f;
	u8 p, ph, used;
	do{//read all three without the sync interrupts changing them in between
		f = GetVsyncCounter() - t_frame;
		ph = sync_phase;
		p = sync_pulse;
	}while(ph != sync_phase || f != (u16)(GetVsyncCounter() - t_frame) || p != sync_pulse);
	renders++;
	if(f == 0)
		used = 17 - p;
	else if(f == 1 && ph == 0)
		used = 17 + (18 - p)/2;
	else if(f == 1 && p > 100)
		used = 26 + 253 - p;
	else{//it ran into the picture, which showed half a redraw
		late_renders++;
		return;
	}
	if(used > render_lines_max)
		render_lines_max = used;
}
#else
#define timing_start()
#define timing_end()
#endif

/* ---------------------------------------------------------------- drawing */

void draw_object(u8 tx, u8 ty, u8 obj){
	const int *m = &map_objects[2 + obj*2];
	for(u8 y=0; y<2; y++){
		SetTile(tx, ty+y, pgm_read_word(m));
		SetTile(tx+1, ty+y, pgm_read_word(m+1));
		m += NUM_OBJECTS*2;
	}
}

void render(){
	u8 i = 0;
	for(u8 y=0; y<LEVEL_H; y++){
		for(u8 x=0; x<LEVEL_W; x++, i++){
			u8 s = grid[i];
			if(is_fire(s)){
				if(((tick>>1) ^ x ^ y) & 1)
					s += FRAME2_FIRE_SM - FIRE_SM;
			}else if(is_water(s)){
				if(tick & 1)
					s += FRAME2_WATER - WATER;
			}else if(is_civilian(s)){
				s = ((tick>>2) & 1) ? CIVILIAN : FRAME2_CIVILIAN;
			}else if(s == BLANK){
				if(is_outside(i))
					s = VOID;
				else if(y && is_wallish(grid[i-LEVEL_W]))//in the shadow of the wall above
					s = FLOOR_SHADOW;
			}else if(s == EXIT2){//the 2 halves of a wide sign
				s = EXIT_RIGHT;
			}else if(s == EXIT1 && x < LEVEL_W-1 && grid[i+1] == EXIT2){
				s = EXIT_LEFT;
			}
			if(s != shown[i]){
				shown[i] = s;
				draw_object(x*2, LEVEL_TOP + y*2, s);
			}
		}
	}
}

void draw_score(){
	draw_number(level, 2, 6, HUD_ROW);
	draw_number(score, 6, 15, HUD_ROW);
	draw_number(bonus, 5, 28, HUD_ROW);
	draw_number(civilians_died, 1, 39, HUD_ROW);
	draw_number(civilians_remaining, 2, 9, INFO_ROW);
}

/* ------------------------------------------------------------- simulation */

void lose_points(u8 n){
	score = (score > n) ? score - n : 0;
}

/* Reduce count of civilians. If it drops to zero, then show
	 a hint to the player to go to the exit and push into it. */
void drop_civilians(u8 why){
	civilians_remaining--;
	if(why == CIVILIAN_DIED)
		civilians_died++;

	if(civilians_died >= MAX_DEATHS)
		game_over = 1;
	else if(civilians_remaining == 0)
		message(PSTR("GO TO EXIT & PUSH!"));
	draw_score();
}

/* What happens when fire reaches a shape: the fire(or blank) that replaces it,
	 FIRE_INFLAM if it does not burn, or FIRE_XLG if it explodes */
u8 flammable(u8 c){
	if(c == OIL || is_leak(c))
		return FIRE_XLG;
	if(is_civilian(c)){
		if(civilian_death_grace)//one died recently, don't kill another yet
			return FIRE_INFLAM;
		drop_civilians(CIVILIAN_DIED);
		sfx(SFX_DIE);
		dying = 14;
		civilian_death_grace = CIVILIAN_GRACE_PERIOD;
		return BLANK;
	}
	if(c == CRATE || c == CRATE_BROKEN){
		lose_points(SCORE_CRATE_BREAK_DEDUCTION);
		return FIRE_LG;
	}
	if(c == AX)
		return FIRE_LG;
	if(c == BLANK)
		return FIRE_SM;
	return FIRE_INFLAM;
}

/* Create an explosion of fire. Neighbors that would also explode are left for
	 the fire to reach later, which gives the chain reaction effect */
void explode(u8 x, u8 y){
	set_shape(x, y, FIRE_LG);
	for(u8 dir=0; dir<8; dir+=2){
		s8 nx = x + DX(dir), ny = y + DY(dir);
		if(in_room(nx, ny)){
			u8 flam = flammable(shape_at(nx, ny));
			if(flam != FIRE_INFLAM && flam != FIRE_XLG)
				set_shape(nx, ny, FIRE_LG);
		}
	}
	exploding = 15;
	spraying = 0;
	TriggerFx(SFX_EXPLODE, 0x90, true);
	TriggerFx(SFX_BOOM, 0xB0, true);
}

/* Draw(or erase) the gas leak beside a broken pipe, depending on the valves */
void broken_pipe(s8 x, s8 y, u8 shape){
	if(!in_room(x, y))
		return;
	u8 c = shape_at(x, y);
	if(open_valves){
		if(c == BLANK)
			set_shape(x, y, shape);
	}else if(is_leak(c))
		set_shape(x, y, BLANK);
}

void rescue(u8 x, u8 y){
	set_shape(x, y, BLANK);
	score += SCORE_CIVILIAN_RESCUE;
	drop_civilians(CIVILIAN_SAVED);
	sfx(SFX_RESCUE);
}

u8 next_to_exit(u8 x, u8 y){
	for(u8 dir=0; dir<8; dir++){
		s8 nx = x + DX(dir), ny = y + DY(dir);
		if(in_room(nx, ny)){
			u8 s = shape_at(nx, ny);
			if(s == DOOR || s == EXIT1 || s == EXIT2)
				return 1;
		}
	}
	return 0;
}

void move_civilian(u8 x, u8 y, u8 rand){
	s8 dx, dy;
	u8 far = nearest_player(x, y, &dx, &dy);
	s8 mx = 0, my = 0;

	if((far == 2 || far == 3) && rand >= 2){//near the player, walk towards him
		mx = (dx > 0) - (dx < 0);
		my = (dy > 0) - (dy < 0);
	}else if(rand < 32){//otherwise(or occasionally), walk a random direction
		u8 dir = rnd() & 7;
		mx = DX(dir);
		my = DY(dir);
	}
	if((mx || my) && in_room(x+mx, y+my) && shape_at(x+mx, y+my) == BLANK){
		set_shape(x, y, BLANK);
		/* The scan goes left to right, top to bottom. Mark workers that moved
			 ahead of it, so they are not moved again in the same pass */
		set_shape(x+mx, y+my, (my > 0 || (my == 0 && mx > 0)) ? CIVILIAN_MOVED : CIVILIAN);
	}
}

/* Grow and spread fire, walk the workers, and leak gas. Runs on alternating
	 spots each step, in a checkerboard fashion */
void cellular_automata(){
	u8 fires = 0;

	for(u8 y=0; y<LEVEL_H; y++){
		for(u8 x=0; x<LEVEL_W; x++){
			u8 shape = shape_at(x, y);
			if(is_fire(shape))
				fires++;
			if(shape == BLANK || shape == WALL || ((x ^ y ^ tick) & 1))
				continue;
			u8 rand = rnd();

			if(shape == FIRE_SM || shape == FIRE_MD){
				if(rand < 14 + heat)
					set_shape(x, y, shape+1);
			}else if(shape == FIRE_LG){
				if(rand < 28 + heat*2){//try to spread
					u8 dir = rnd() & 7;
					s8 nx = x + DX(dir), ny = y + DY(dir);
					if(in_room(nx, ny)){
						u8 burn = flammable(shape_at(nx, ny));
						if(burn == FIRE_XLG)
							explode(nx, ny);
						else if(burn != FIRE_INFLAM)
							set_shape(nx, ny, burn);
					}
				}
			}else if(shape == CIVILIAN){
				/* A worker being led(the player is near) leaves when he reaches the
					 way out. One left alone there still waits for the player */
				s8 dx, dy;
				if(nearest_player(x, y, &dx, &dy) <= 3 && next_to_exit(x, y))
					rescue(x, y);
				else
					move_civilian(x, y, rand);
			}else if(shape == CIVILIAN_MOVED){
				set_shape(x, y, CIVILIAN);
			}else if(shape == PIPE_BROKEN_UP_DOWN && rand < 128){
				broken_pipe(x-1, y, GASLEAK_LEFT);
				broken_pipe(x+1, y, GASLEAK_RIGHT);
			}else if(shape == PIPE_BROKEN_LEFT_RIGHT && rand < 128){
				broken_pipe(x, y-1, GASLEAK_UP);
				broken_pipe(x, y+1, GASLEAK_DOWN);
			}
		}
	}

	/* Flare-up: an ember lights a random empty spot inside, away from the
		 firefighters. More often the hotter it is */
	if(fires && !(tick & 3) && rnd() < heat*2){
		u8 i = rnd(), x = i % LEVEL_W, y = i / LEVEL_W;
		s8 dx, dy;
		if(i < LEVEL_SPAN && grid[i] == BLANK && !is_outside(i) && nearest_player(x, y, &dx, &dy) > 2){
			set_shape(x, y, FIRE_SM);
			TriggerFx(SFX_CRACKLE+3, 0xC0, true);
		}
	}

	/* Crackling fire: the more fire, the more often and louder. Each crackle is
		 a random one of 4 sounds at a random volume; the roar only for a big fire */
	if(fires && !exploding && !spraying && (rnd() & 63) < 12 + fires){
		u8 r = rnd(), k = r & 3;
		if(k == 3 && fires < 8)
			k = 0;
		TriggerFx(SFX_CRACKLE + k, 0x30 + min(fires, 60)*2 + (r & 0x30), true);
	}
}

void erase_water(){
	for(u8 i=0; i<LEVEL_SPAN; i++)
		if(is_water(grid[i]))
			grid[i] = BLANK;
}

/* Returns 1 if the water can continue past this spot */
u8 spray(s8 x, s8 y, u8 want_shape){
	if(!in_room(x, y))
		return 0;
	u8 shape = shape_at(x, y);
	if(shape == BLANK){
		set_shape(x, y, want_shape);
		return 1;
	}
	if(shape == FIRE_LG || shape == FIRE_MD)//shrink it
		set_shape(x, y, shape-1);
	else if(shape == FIRE_SM || is_leak(shape))//extinguish
		set_shape(x, y, BLANK);
	return 0;
}

void face(s8 dx, s8 dy){//sideways for diagonals
	if(dx)
		ply_dir = (dx > 0);
	else if(dy)
		ply_dir = (dy > 0) ? 3 : 2;
}

/* Spray the spot next to the player, and if that is clear the 3 behind it.
	 Order must match water_cells() in tools/make_assets.py */
void spray_dir(u8 dir){
	s8 dx = DX(dir), dy = DY(dir);
	u8 w = WATER + dir*4;

	face(dx, dy);
	if(!spray(ply_x+dx, ply_y+dy, w))
		return;
	if(dx && dy){
		spray(ply_x+2*dx, ply_y+dy, w+1);
		spray(ply_x+dx, ply_y+2*dy, w+2);
		spray(ply_x+2*dx, ply_y+2*dy, w+3);
	}else{
		for(s8 k=-1; k<=1; k++)
			spray(ply_x + 2*dx + (dy ? k:0), ply_y + 2*dy + (dx ? k:0), w+2+k);
	}
}

/* ----------------------------------------------------------------- player */

u8 try_move(s8 dx, s8 dy){//returns 0 if nothing could be done in this direction
	s8 want_x = ply_x + dx, want_y = ply_y + dy;
	s8 push_x = want_x + dx, push_y = want_y + dy;

	if((!dx && !dy) || !in_room(want_x, want_y))
		return 0;

	u8 shape = shape_at(want_x, want_y);
	if(shape == BLANK || is_water(shape) || shape == AX){
		if(shape == AX){
			have_ax = 1;
			Print(38, INFO_ROW, PSTR("AX"));
			sfx(SFX_AX);
			score += SCORE_AX_COLLECT;
			draw_score();
		}else if(tick & 1)
			TriggerFx(SFX_STEP, 0x50, false);
	}else if(have_ax && (shape == CRATE || shape == CRATE_BROKEN)){//chop it
		set_shape(want_x, want_y, shape == CRATE ? CRATE_BROKEN : BLANK);
		sfx(SFX_CHOP);
		lose_points(SCORE_CRATE_BREAK_DEDUCTION);
		draw_score();
		return 1;
	}else if(shape == CRATE || shape == CRATE_BROKEN || shape == OIL || is_civilian(shape)){//push it
		if(!in_room(push_x, push_y))
			return 1;
		u8 behind = shape_at(push_x, push_y);
		if(behind != BLANK && !is_water(behind))
			return 1;
		set_shape(push_x, push_y, shape);
		sfx(SFX_PUSH);
	}else if(shape == VALVE_OPEN || shape == VALVE_CLOSED){
		if(!toggling_valve){//only if we weren't already pressing into it
			toggling_valve = 1;
			if(shape == VALVE_OPEN){
				set_shape(want_x, want_y, VALVE_CLOSED);
				open_valves--;
			}else{
				set_shape(want_x, want_y, VALVE_OPEN);
				open_valves++;
			}
			sfx(SFX_VALVE);
		}
		return 1;
	}else if((shape == PIPE_UP_DOWN || shape == PIPE_LEFT_RIGHT) && have_ax){//oops
		set_shape(want_x, want_y, shape+1);
		sfx(SFX_PIPE);
		lose_points(SCORE_PIPE_BREAK_DEDUCTION);
		draw_score();
		return 1;
	}else if(shape == DOOR || shape == EXIT1 || shape == EXIT2){
		for(u8 dir=0; dir<8; dir++){//save any workers next to us
			s8 x = ply_x + DX(dir), y = ply_y + DY(dir);
			if(in_room(x, y) && is_civilian(shape_at(x, y)))
				rescue(x, y);
		}
		if(civilians_remaining == 0)
			exiting++;
		return 1;
	}else
		return 0;

	set_shape(ply_x, ply_y, BLANK);
	ply_x = want_x;
	ply_y = want_y;
	return 1;
}

s8 axis(u16 b, u16 neg, u16 pos){
	return ((b & pos) != 0) - ((b & neg) != 0);
}

void move_player(u16 b){
	s8 dx = 0, dy = 0;
	if(!(b & (BTN_SL|BTN_SR))){//holding a shoulder button aims instead
		dx = axis(b, BTN_LEFT, BTN_RIGHT);
		dy = axis(b, BTN_UP, BTN_DOWN);
	}

	if(dx || dy){
		face(dx, dy);
		/* try the exact direction, then just vertical, then just horizontal */
		if(!try_move(dx, dy) && dx && dy && !try_move(0, dy))
			try_move(dx, 0);
	}else
		toggling_valve = 0;
	set_shape(ply_x, ply_y, ply_shape());
}

void move_players(){
	u8 was_exiting = exiting;
	for(u8 p=0; p<num_players; p++){
		load_player(p);
		move_player(held[p]);
		save_player();
	}
	if(exiting == was_exiting && exiting){//nobody is pushing the exit any more
		exiting = 0;
		message(PSTR("GO TO EXIT & PUSH!"));
	}else if(exiting && (exiting & 7) == 1 && exiting < EXIT_CNT*8){
		u8 x = message(PSTR("LEAVING IN  "));
		SetFont(x+11, MSG_ROW, EXIT_CNT - (exiting>>3) + CHAR_ZERO);
	}
}

u8 spray_player(u16 b){//returns 1 if he sprays
	s8 dx, dy;

	if(b & PAD_FIRE){//the face buttons are laid out like a second stick
		dx = axis(b, BTN_Y, BTN_A);
		dy = axis(b, BTN_X, BTN_B);
	}else if(b & (BTN_SL|BTN_SR)){
		dx = axis(b, BTN_LEFT, BTN_RIGHT);
		dy = axis(b, BTN_UP, BTN_DOWN);
	}else
		dx = dy = 0;

	if(!dx && !dy)
		return 0;
	for(u8 dir=0; dir<8; dir++)
		if(DX(dir) == dx && DY(dir) == dy)
			spray_dir(dir);
	set_shape(ply_x, ply_y, ply_shape());
	return 1;
}

void spray_players(){
	u8 any = 0;
	for(u8 p=0; p<num_players; p++){
		load_player(p);
		any |= spray_player(held[p]);
		save_player();
	}
	if(!any){
		if(spraying)
			quiet();
	}else if(!spraying && !exploding){
		spraying = 1;
		TriggerFx(SFX_SPRAY, 0x38, true);
	}
}

/* ------------------------------------------------------------------ level */

/* Empty spots joined to the edge of the screen by other empty spots are outside
	 the building. Only the drawing uses this: for the game they are still empty */
void find_outside(){
	u8 changed = 1;
	memset(outside, 0, sizeof(outside));
	while(changed){
		changed = 0;
		u8 i = 0;
		for(u8 y=0; y<LEVEL_H; y++){
			for(u8 x=0; x<LEVEL_W; x++, i++){
				if(grid[i] != BLANK || is_outside(i))
					continue;
				if(x == 0 || y == 0 || x == LEVEL_W-1 || y == LEVEL_H-1 ||
				   is_outside(i-1) || is_outside(i+1) || is_outside(i-LEVEL_W) || is_outside(i+LEVEL_W)){
					outside[i>>3] |= 1<<(i&7);
					changed = 1;
				}
			}
		}
	}
}

/* Player 2 starts next to player 1: to the side if there is room */
void place_player2(){
	static const u8 order[8] PROGMEM = { 2, 6, 4, 0, 1, 3, 5, 7 };
	u8 x = players[0].x, y = players[0].y;
	for(u8 k=0; k<8; k++){
		u8 dir = pgm_read_byte(&order[k]);
		s8 nx = x + DX(dir), ny = y + DY(dir);
		if(in_room(nx, ny) && shape_at(nx, ny) == BLANK){
			x = nx;
			y = ny;
			break;
		}
	}
	if(x == players[0].x && y == players[0].y){//boxed in: the first empty spot inside
		for(u8 i=0; i<LEVEL_SPAN; i++)
			if(grid[i] == BLANK && !is_outside(i)){
				x = i % LEVEL_W;
				y = i / LEVEL_W;
				break;
			}
	}
	players[1].x = x;
	players[1].y = y;
	set_shape(x, y, FIREFIGHTER2_RIGHT);
}

void load_level(){
	const u8 *src = &levels_data[pgm_read_word(&levels_start[level-1])];//run-length coded, see make_assets.py
	u8 run = 0, c = 0, s = BLANK;

	civilians_remaining = open_valves = 0;
	for(u8 i=0; i<LEVEL_SPAN; i++){
		if(!run){
			c = pgm_read_byte(src++);
			run = (c >> 5) + 1;
			c &= 31;
			s = (c == 0) ? BLANK : (c == LEVEL_START_SYMBOL) ? FIREFIGHTER_RIGHT : pgm_read_byte(&level_shapes[c-1]);
		}
		run--;
		if(c == LEVEL_START_SYMBOL){
			players[0].x = i % LEVEL_W;
			players[0].y = i / LEVEL_W;
		}
		if(s == CIVILIAN)
			civilians_remaining++;
		else if(s == VALVE_OPEN)
			open_valves++;
		grid[i] = s;
	}
	find_outside();
	if(num_players == 2)
		place_player2();
}

void start_level(){//draw and set initial state of the level
	quiet();
	end_effects();
	ClearVram();
	memset(shown, 0xFF, sizeof(shown));//nothing is drawn yet: render() draws every spot
	Print(0, HUD_ROW, PSTR("LEVEL:   SCORE:       BONUS:      LOST:"));
	Print(1, INFO_ROW, PSTR("WORKERS:"));

	load_level();
	bonus = (level<10) ? 1000UL*level : 10000;
	heat = level + (num_players == 2 ? 6 : 0);
	bonus_tick = 0;
	for(u8 p=0; p<2; p++){
		players[p].dir = 1;
		players[p].toggling_valve = 0;
	}
	have_ax = exiting = civilian_death_grace = 0;

	draw_score();
	render();
	blink_message(PSTR("GET READY!"));
	WaitFrames(30);
	clear_message();
	if(civilians_remaining == 0)
		message(PSTR("GO TO EXIT & PUSH!"));
	next_step = GetVsyncCounter();
}

/* Count the bonus into the score, with a rising scale */
void bonus_tally(){
	static const u8 scale[7] PROGMEM = { 0, 2, 4, 5, 7, 9, 11 };
	u16 deduct = bonus/23 + 1;
	u8 n = 0;

	while(bonus){
		if(deduct > bonus)
			deduct = bonus;
		bonus -= deduct;
		score += deduct;
		draw_score();
		TriggerNote(0, SFX_TALLY, 48 + (n/7)*12 + pgm_read_byte(&scale[n%7]), 0xD0);
		n++;
		WaitFrames(4);
	}
	WaitFrames(40);
}

void level_end_bonus(){
	u8 danger = 0;

	blink_message(PSTR("LEVEL COMPLETE!!"));
	WaitFrames(40);
	if(bonus){
		blink_message(PSTR("TIME BONUS!"));
		bonus_tally();
	}else{
		blink_message(PSTR("NO TIME BONUS."));
		WaitFrames(40);
	}

	for(u8 i=0; i<LEVEL_SPAN; i++)
		if(is_fire(grid[i]) || is_leak(grid[i]))
			danger = 1;
	if(!danger){
		bonus = SCORE_NO_FIRE_BONUS;
		draw_score();
		blink_message(PSTR("SAFETY BONUS!"));
		bonus_tally();
	}else{
		blink_message(PSTR("NO SAFETY BONUS."));
		WaitFrames(60);
	}
}

/* ------------------------------------------------------------------- game */

void play_game();
#include "network/firefighter_net.inc"

/* Wait for the next game step, gathering input and animating effects. Steps are
	 due every TICK_FRAMES frames by the kernel's vsync count, so a step that runs
	 past the end of a frame does not push back every step after it */
void wait_step(){
	held[0] = held[1] = tapped = 0;
	next_step += TICK_FRAMES;
	if((s16)(GetVsyncCounter() - next_step) >= 0)//a step or more behind: start over from now
		next_step = GetVsyncCounter() + TICK_FRAMES;
	while((s16)(GetVsyncCounter() - next_step) < 0){
		WaitFrames(1);
		held[0] |= pad[0] & ~oldpad[0];
		held[1] |= pad[1] & ~oldpad[1];
		tapped |= Pressed();
		if(exploding)//shake the screen
			SetRenderingParameters(FIRST_RENDER_LINE + ((GetVsyncCounter()*7) & 3), FRAME_LINES);//not rnd(): that is the game's
		if(dying)//only let red through
			DDRC = (dying & 2) ? 0x07 : 0xFF;
	}
	held[0] |= pad[0];
	held[1] |= pad[1];

	if(exploding && --exploding == 0)
		SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
	if(dying && --dying == 0)
		DDRC = 0xFF;
}

u8 quit_menu(){
	u8 quit = 0;

	quiet();
	end_effects();
	while(1){
		message(quit ? PSTR("QUIT TO TITLE? >YES<  NO ") : PSTR("QUIT TO TITLE?  YES  >NO<"));
		do WaitFrames(1); while(!(Pressed() & (PAD_DIRS|BTN_SELECT|BTN_START|PAD_FIRE)));
		if(Pressed() & (BTN_START|PAD_FIRE))
			break;
		quit ^= 1;
		sfx(SFX_MENU);
	}
	if(civilians_remaining)
		clear_message();
	else
		message(PSTR("GO TO EXIT & PUSH!"));
	next_step = GetVsyncCounter();
	return quit;
}

void play_game(){
	tick = 0;
	leave_confirm = 0;
	score = 0;
	civilians_died = 0;
	game_over = 0;
	level = start_at_level;
	start_level();

	while(!game_over){
		wait_step();
		tick++;

		if(online){//no pause: START twice leaves the game
			if(leave_confirm && !--leave_confirm)
				clear_message();
			if(tapped & BTN_START){
				if(leave_confirm)
					net.quit = 1;
				else{
					leave_confirm = 20;
					message(PSTR("START AGAIN TO LEAVE"));
				}
			}
			if(!net_step())
				break;
		}else if((tapped & BTN_START) && quit_menu()){
			ClearVram();
			return;
		}

		move_players();
		cellular_automata();
		erase_water();//after the fire had its turn: wet spots don't ignite
		spray_players();
		/* Redraw right after the next picture ends: mode 1 stops the CPU while it
			 draws, so a redraw started earlier could be shown half done */
		ClearVsyncFlag();
		WaitVsync(1);
		timing_start();
		render();
		timing_end();

		if(++bonus_tick == 50){//tick down bonus points as time goes on..
			bonus_tick = 0;
			if(bonus)
				bonus -= 100;
			draw_score();
		}
		if(civilian_death_grace)
			civilian_death_grace--;

		if(exiting >= EXIT_CNT*8 && !game_over){//level complete?
			quiet();
			end_effects();
			for(u8 p=0; p<num_players; p++)
				set_shape(players[p].x, players[p].y, BLANK);
			erase_water();
			render();
			level_end_bonus();
			if(++level > NUM_LEVELS)
				level = 1;
			start_level();
		}
	}

	quiet();
	end_effects();
	if(!game_over){//online, and the game ended early
		WaitFrames(90);
		ClearVram();
		return;
	}
	DDRC = 0x07;//everything in shades of red
	blink_message(PSTR("G A M E   O V E R"));
	WaitFrames(30);
	wait_button();
	ClearVram();
	DDRC = 0xFF;
}

/* ------------------------------------------------------------ high scores */

u32 get_score(u8 i){
	u8 *s = high_scores[i].score;
	return s[0] | ((u16)s[1]<<8) | ((u32)s[2]<<16);
}

void set_score(u8 i, u32 val){
	u8 *s = high_scores[i].score;
	s[0] = val;
	s[1] = val>>8;
	s[2] = val>>16;
}

void load_high_scores(){
	if(EepromReadBlock(EEPROM_ID, &score_block) == 0)
		return;
	score_block.id = EEPROM_ID;
	for(u8 i=0; i<NUM_SCORES; i++){
		memcpy_P(high_scores[i].name, PSTR("UZE"), 3);
		set_score(i, 5000 - i*1000);
	}
}

void draw_high_scores(){
	ClearVram();
	print_centered(5, PSTR("HI SCORES"));
	for(u8 i=0; i<NUM_SCORES; i++){
		draw_number(i+1, 1, 12, 9+i*2);
		for(u8 c=0; c<3; c++)
			SetFont(15+c, 9+i*2, high_scores[i].name[c]-32);
		draw_number(get_score(i), 6, 21, 9+i*2);
	}
}

void show_high_scores(){
	draw_high_scores();
	wait_button();
	sfx(SFX_MENU);
}

void register_high_score(){//if the score made the table, enter initials and save
	u8 pos = 0, cursor = 0;

	while(pos < NUM_SCORES && score <= get_score(pos))
		pos++;
	if(pos == NUM_SCORES)
		return;
	for(u8 i=NUM_SCORES-1; i>pos; i--)
		high_scores[i] = high_scores[i-1];
	memcpy_P(high_scores[pos].name, PSTR("AAA"), 3);
	set_score(pos, score);

	draw_high_scores();
	print_centered(21, PSTR("ENTER YOUR INITIALS"));
	while(cursor < 3){
		u8 *c = &high_scores[pos].name[cursor];
		for(u8 i=0; i<3; i++)
			SetFont(15+i, 10+pos*2, i == cursor ? '^'-32 : 0);
		SetFont(15+cursor, 9+pos*2, *c-32);

		do WaitFrames(1); while(!Pressed());
		u16 b = Pressed();
		if(b & BTN_UP)
			*c = (*c == 'Z') ? ' ' : (*c == ' ') ? 'A' : *c+1;
		else if(b & BTN_DOWN)
			*c = (*c == 'A') ? ' ' : (*c == ' ') ? 'Z' : *c-1;
		else if(b & BTN_LEFT){
			if(cursor)
				cursor--;
		}else if(b & (BTN_RIGHT|PAD_FIRE|BTN_START))
			cursor++;
		sfx(SFX_MENU);
	}
	EepromWriteBlock(&score_block);
	print_centered(21, PSTR("                   "));
	show_high_scores();
}

/* ---------------------------------------------------------------- screens */

void Intro(){
	ClearVram();
	Print(3,  3, PSTR("ORIGINAL ATARI 8BIT VERSION"));
	Print(3,  4, PSTR("BY BILL KENDRICK"));
	Print(3,  5, PSTR("NEWBREEDSOFTWARE.COM"));

	Print(3,  8, PSTR("NEW UZEBOX CODE, GRAPHICS"));
	Print(3,  9, PSTR("AND SOUND"));
	Print(3, 10, PSTR("BY LEE WEBER 2024"));

	Print(3, 13, PSTR("RELEASED UNDER GPL V3.0"));
	FadeIn(1, true);
	for(u8 i=0; i<180; i++){
		WaitFrames(1);
		if(Pressed())
			break;
	}
	FadeOut(2, true);
	ClearVram();
	FadeIn(1, false);
}

void show_help(){
	static const u8 objs[7] PROGMEM = { CIVILIAN, EXIT1, FIRE_LG, CRATE, AX, OIL, VALVE_OPEN };

	ClearVram();
	print_centered(1, PSTR("HOW TO PLAY"));
	for(u8 i=0; i<7; i++)
		draw_object(2, 3+i*2, pgm_read_byte(&objs[i]));
	Print(5,  4, PSTR("LEAD WORKERS TO THE EXIT"));
	Print(5,  6, PSTR("PUSH INTO IT TO LET THEM OUT"));
	Print(5,  8, PSTR("SPRAY FIRE UNTIL IT IS GONE"));
	Print(5, 10, PSTR("PUSH CRATES, OR SLIP BY DIAGONALLY"));
	Print(5, 12, PSTR("AN AX CHOPS CRATES...AND PIPES"));
	Print(5, 14, PSTR("BARRELS AND LEAKING GAS EXPLODE"));
	Print(5, 16, PSTR("CLOSE ALL VALVES TO STOP LEAKS"));

	Print(2, 19, PSTR("D-PAD      MOVE"));
	Print(2, 20, PSTR("Y X A B    SPRAY (LIKE A 2ND STICK)"));
	Print(2, 21, PSTR("L/R+D-PAD  STAND STILL AND SPRAY"));
	Print(2, 22, PSTR("START      PAUSE OR QUIT"));
	Print(2, 23, PSTR("2P GAME    A FIREFIGHTER FOR EACH PAD"));
	Print(2, 24, PSTR("UZENET 2P  THE SAME, ONLINE"));
	Print(2, 25, PSTR("LOSE 3 WORKERS AND THE GAME ENDS!"));
	wait_button();
	sfx(SFX_MENU);
}

#define MENU_X		15
#define MENU_Y		20
#define MENU_1P		0
#define MENU_2P		1
#define MENU_ONLINE	2
#define MENU_LEVEL	3
#define MENU_HELP	4
#define MENU_SCORES	5
#define MENU_ITEMS	6

u8 Title(){//returns the chosen menu item
	static u8 cursor = 0;

	ClearVram();
	SetTileTable((const char*)title_tiles);//VRAM holds tile addresses, so both tables can be on screen
	DrawMap(2, 2, map_title);
	SetTileTable((const char*)tile_data);
	Print(MENU_X, MENU_Y+0, PSTR("1P GAME"));
	Print(MENU_X, MENU_Y+1, PSTR("2P GAME"));
	Print(MENU_X, MENU_Y+2, PSTR("UZENET 2P"));
	Print(MENU_X, MENU_Y+3, PSTR("LEVEL <  >"));
	Print(MENU_X, MENU_Y+4, PSTR("HOW TO PLAY"));
	Print(MENU_X, MENU_Y+5, PSTR("HI SCORES"));

	while(1){
		for(u8 i=0; i<MENU_ITEMS; i++)
			SetFont(MENU_X-2, MENU_Y+i, i == cursor ? '>'-32 : 0);
		draw_number(start_at_level, 2, MENU_X+7, MENU_Y+MENU_LEVEL);

		do WaitFrames(1); while(!Pressed());//also stirs the random numbers
		u16 b = Pressed();
		if(b & BTN_UP)
			cursor = cursor ? cursor-1 : MENU_ITEMS-1;
		else if(b & (BTN_DOWN|BTN_SELECT))
			cursor = (cursor+1) % MENU_ITEMS;
		else if(cursor == MENU_LEVEL){
			if(b & BTN_LEFT)
				start_at_level = (start_at_level > 1) ? start_at_level-1 : NUM_LEVELS;
			else if(b & (BTN_RIGHT|PAD_FIRE))
				start_at_level = (start_at_level < NUM_LEVELS) ? start_at_level+1 : 1;
			else if(b & BTN_START){
				sfx(SFX_MENU);
				return MENU_1P;
			}
		}else if(b & (BTN_START|PAD_FIRE)){
			sfx(SFX_MENU);
			return cursor;
		}
		sfx(SFX_MENU);
	}
}

#include "network/vendor/uzenet_rom_identity.h"
/* Lets Uzenet's ROM catalog check which game and build this is. Raise the
	 build for each release published there */
UZENET_ROM_IDENTITY_DEFINE(rom_identity, "FIREFGT1", 4);

int main(){
	UZENET_ROM_IDENTITY_KEEP(rom_identity);
	InitMusicPlayer(patches);
	SetMasterVolume(224);
	SetTileTable((const char*)tile_data);
	SetFontTable((const char*)tile_data);//the font is the first tiles of the sheet
	SetUserPostVsyncCallback(LatchPads);
	load_high_scores();
	Intro();

	while(1){
		u8 choice = Title();
		if(choice == MENU_HELP)
			show_help();
		else if(choice == MENU_SCORES)
			show_high_scores();
		else if(choice == MENU_ONLINE)
			net_play();//online scores are not saved
		else{
			num_players = (choice == MENU_2P) ? 2 : 1;
			play_game();
			if(game_over)
				register_high_score();
		}
	}
}
