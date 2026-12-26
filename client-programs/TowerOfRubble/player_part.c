#include "TowerOfRubble.h"


u8 HighScore(u8 p, u8 *name, u8 *draw){
	u16 eoff = 4;	// first slot starts after 4-byte header
	struct EepromBlockStruct ebs;
	u8 base = FIRST_ALPHA_TILE+RAM_TILES_COUNT;

	ebs.id = TOWER_OF_RUBBLE_EEPROM_ID;

	// Ensure block exists / init from defaults
	if(EepromReadBlock(ebs.id, &ebs)){	// doesn't exist?
		for(u8 i=0; i<30; i++)
			ebs.data[i] = pgm_read_byte(&default_eeprom_data[i]);
		EepromWriteBlock(&ebs);
		if(EepromReadBlock(ebs.id, &ebs))	// init failed?
			return 255;
	}

	// -----------------------------------------------------------------------
	// MODE 3: draw existing entry "p" at tile pointer "draw"
	// -----------------------------------------------------------------------
	if(draw != NULL){
		if(p >= NUM_EEPROM_ENTRIES)
			return 255;

		eoff = (u16)4 + (u16)p*(u16)EEPROM_SLOT_SIZE;

		u8 b0 = ebs.data[eoff+0];
		u8 b1 = ebs.data[eoff+1];
		u8 b2 = ebs.data[eoff+2];
		u8 b3 = ebs.data[eoff+3];

		u8 c0 = b0 & 0x3f;
		u8 c1 = b1 & 0x3f;
		u8 c2 = b2 & 0x3f;
		u8 c3 = b3 & 0x3f;
		u8 c4 = ((b0 >> 6) & 0x03) |
		        (((b1 >> 6) & 0x03) << 2) |
		        (((b2 >> 6) & 0x03) << 4) |
		        (((b3 >> 6) & 0x03) << 6);
		c4 &= 0x3f;

		draw[0] = c0 + base;
		draw[1] = c1 + base;
		draw[2] = c2 + base;
		draw[3] = c3 + base;
		draw[4] = c4 + base;

		u16 s = (u16)((u16)ebs.data[eoff+4] << 8);
		s |= (u16)ebs.data[eoff+5];

		u16 off = (u16)(draw - vram);
		u8 x = (u8)(off % VRAM_TILES_H);
		u8 y = (u8)(off / VRAM_TILES_H);

		TorPrintInt(x+6, y, s);

		return p;
	}

	// -----------------------------------------------------------------------
	// MODE 1 + 2: find slot for pscore[p] (query / write)
	// -----------------------------------------------------------------------
	u8 best = 255;
	eoff = 4;

	for(u8 i=0; i<NUM_EEPROM_ENTRIES; i++){
		u16 scoff = eoff + 4;	// score is after 4 bytes of packed name
		u16 s = (u16)((u16)ebs.data[scoff] << 8);
		s |= (u16)ebs.data[scoff+1];

		if(pscore[p] > s){
			best = i;
			eoff = (u16)4 + (u16)i*(u16)EEPROM_SLOT_SIZE;	// slot start
			break;
		}
		eoff += EEPROM_SLOT_SIZE;
	}

	// MODE 1: query only
	if(name == NULL)
		return best;

	// MODE 2: write name + score into found slot
	if(best == 255)
		return 255;	// didn't place

	//shift down scores + names from bottom to 'best'
	for(s8 i = (s8)(NUM_EEPROM_ENTRIES - 1); i > (s8)best; i--){
		u16 dst = 4 + (u16)i      * EEPROM_SLOT_SIZE;
		u16 src = 4 + (u16)(i - 1)* EEPROM_SLOT_SIZE;
		for(u8 b=0; b<EEPROM_SLOT_SIZE; b++)
			ebs.data[dst + b] = ebs.data[src + b];
	}
	eoff = (u16)4 + (u16)best*(u16)EEPROM_SLOT_SIZE;
	u8 c0 = (name[0] - base) & 0x3f;
	u8 c1 = (name[1] - base) & 0x3f;
	u8 c2 = (name[2] - base) & 0x3f;
	u8 c3 = (name[3] - base) & 0x3f;
	u8 c4 = (name[4] - base) & 0x3f;

	ebs.data[eoff+0] = c0 | (((c4 >> 0) & 0x03) << 6);	// bits 1:0
	ebs.data[eoff+1] = c1 | (((c4 >> 2) & 0x03) << 6);	// bits 3:2
	ebs.data[eoff+2] = c2 | (((c4 >> 4) & 0x03) << 6);	// bits 5:4
	ebs.data[eoff+3] = c3 | (((c4 >> 6) & 0x03) << 6);	// bits 7:6

	u16 score = pscore[p];
	ebs.data[eoff+4] = (u8)((score >> 8) & 0xff);
	ebs.data[eoff+5] = (u8)(score & 0xff);

	EepromWriteBlock(&ebs);
	return best;
}

u8 IsSolidT(u8 x, u8 y){
	u8 t = vram[(y*VRAM_TILES_H)+x];
	if(t < FIRST_GROUND_TILE+RAM_TILES_COUNT || t > LAST_GROUND_BEAM_TILE+RAM_TILES_COUNT)
		return 0;
	return 1;
}



u8 IsSolidP(u8 x, u8 y){
	x>>=3;
	y>>=3;
	u8 t = vram[(y*VRAM_TILES_H)+x];
	if(t < FIRST_GROUND_TILE+RAM_TILES_COUNT || t > LAST_GROUND_BEAM_TILE+RAM_TILES_COUNT)
		return 0;
	return 1;
}



void ResetSprites(){
	sprite_num = 0;
	for(u8 i=0;i<MAX_SPRITES;i++)
		sprites[i].flags = SPRITE_OFF;
}



void SetSprite(u8 x, u8 y, u8 t, u8 f){
	sprites[sprite_num].x = x;
	sprites[sprite_num].y = y;
	sprites[sprite_num].tileIndex = t;
	sprites[sprite_num++].flags = f;
}


void debug_pstate(){return;
TorPrintInt(10,8,poffset[0]);
if(pstate[0] & STATE_RIGHT){TorPrint(10,10,PSTR("RIGHT"));}else{TorPrint(10,10,PSTR("LEFT-"));}
if((pstate[0] &127) == STATE_FLIP){TorPrint(10,9,PSTR("FLIP"));}else{TorPrint(10,9,PSTR("----"));}
if((pstate[0] &127) == STATE_RUN){TorPrint(10,11,PSTR("RUN"));}else{TorPrint(10,11,PSTR("---"));}
if((pstate[0] &127) == STATE_HOP){TorPrint(10,12,PSTR("HOP"));}else{TorPrint(10,12,PSTR("---"));}
if((pstate[0] &127) == STATE_HANG){TorPrint(10,13,PSTR("HANG"));}else{TorPrint(10,13,PSTR("----"));}
if((pstate[0] &127) == STATE_JUMP){TorPrint(10,14,PSTR("JUMP"));}else{TorPrint(10,14,PSTR("----"));}
if((pstate[0] &127) == STATE_CLIMB_U){TorPrint(10,15,PSTR("CLIMB U"));}else{TorPrint(10,15,PSTR("-------"));}
if((pstate[0] &127) == STATE_CLIMB_D){TorPrint(10,16,PSTR("CLIMB D"));}else{TorPrint(10,16,PSTR("-------"));}
}

u8 IsDangerBelow(u8 cx, u8 cy){
	// cy, cx are tile coords; look one tile *under* the player tile row
	if(cy+1 >= SCREEN_TILES_V)
		return 1; // off bottom == bad

	u16 off = ((u16)(cy+1)*(u16)VRAM_TILES_H) + cx;
	u8 t = vram[off];

	// Active lava
	if(t >= RAM_TILES_COUNT+FIRST_LAVA_TILE &&
	   t <= RAM_TILES_COUNT+LAST_LAVA_TILE)
		return 1;

	// Ground dissolving away
	if(t >= RAM_TILES_COUNT+FIRST_GROUND_DISSOLVE_TILE &&
	   t <= RAM_TILES_COUNT+LAST_GROUND_DISSOLVE_TILE)
		return 1;

	// Ground currently being hit by a horizontal beam
	if(t >= RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE &&
	   t <= RAM_TILES_COUNT+LAST_GROUND_BEAM_TILE)
		return 1;

	// Beam blocks themselves are lethal if they “land” under you
	if(t >= RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE &&
	   t <= RAM_TILES_COUNT+LAST_BEAM_BLOCK_TILE)
		return 1;

	return 0;
}

u8 AIThink(u8 p){
	u8 buttons = 0;

	// Position in tiles
	u8 cx = px[p] >> 3;
	u8 cy = py[p] >> 3;

	// Basic tile info
	u8 solid_here = IsSolidT(cx, cy+1);
	u8 solid_left = (cx>1) ? IsSolidT(cx-1, cy+1) : 0;
	u8 solid_right = (cx<SCREEN_TILES_H-2) ? IsSolidT(cx+1, cy+1) : 0;

	// Simple state-based “intent”
	u8 state = (pstate[p] & 127);

	// 1) If falling, do nothing; let physics/state machine handle it
	if(state == STATE_FALLING || state == STATE_DYING || state == STATE_HISCORE){
		return 0;
	}

	// 2) If we're on solid ground but the tile below is about to be lava-ish,
	// try to move sideways to another safe column
	if(solid_here && IsDangerBelow(cx, cy)){
		// prefer side that is solid + not lava
		if(solid_left && !IsDangerBelow(cx-1, cy)){
			buttons |= BTN_LEFT;
		}else if(solid_right && !IsDangerBelow(cx+1, cy)){
			buttons |= BTN_RIGHT;
		}else{
			// both sides bad: pick a random direction to “panic”
			if(GetPrngNumber(0) & 1)
				buttons |= BTN_LEFT;
			else
				buttons |= BTN_RIGHT;
		}
		return buttons;
	}

	// 3) If there is *no* solid under us, we’re on a platform edge / hole;
	// try to step onto a neighbor with floor
	if(!solid_here){
		if(solid_left && !IsDangerBelow(cx-1, cy)){
			buttons |= BTN_LEFT;
		}else if(solid_right && !IsDangerBelow(cx+1, cy)){
			buttons |= BTN_RIGHT;
		}else{
			// nothing good around: hope for a hang
			if(pstate[p] & STATE_RIGHT)
				buttons |= BTN_LEFT;   // jump toward ledge on left
			else
				buttons |= BTN_RIGHT;  // or right
		}
		return buttons;
	}

	// 4) On solid ground and not in immediate danger: wander horizontally,
	// but avoid stepping into holes directly ahead.
	// Keep previous facing if possible.
	u8 facing_right = (pstate[p] & STATE_RIGHT) ? 1 : 0;

	if(facing_right){
		// check next tile to the right
		u8 nx = cx+1;
		u8 solid_next = (nx < SCREEN_TILES_H-1) ? IsSolidT(nx, cy+1) : 0;

		if(!solid_next || IsDangerBelow(nx, cy)){
			// about to walk into hole or lava -> flip direction
			buttons |= BTN_LEFT;
		}else{
			buttons |= BTN_RIGHT; // keep running right
		}
	}else{
		u8 nx = cx-1;
		u8 solid_next = (nx > 0) ? IsSolidT(nx, cy+1) : 0;

		if(!solid_next || IsDangerBelow(nx, cy)){
			buttons |= BTN_RIGHT; // flip
		}else{
			buttons |= BTN_LEFT;  // keep running left
		}
	}

	// 5) Occasionally try to climb if there’s a block next to us
	// This just gives some vertical motion, not a smart climb.
	if((GetPrngNumber(0) & 15) == 0){
		u8 adjx = facing_right ? cx+1 : cx-1;
		if(adjx > 0 && adjx < SCREEN_TILES_H-1){
			if(IsSolidT(adjx, cy) && !IsSolidT(adjx, cy-1)){
				buttons |= BTN_UP; // grab ledge / climb
			}
		}
	}

	return buttons;
}

u8 UpdatePlayers(){
	ResetSprites();
	if(game_state & GS_TITLE_SCREEN)
		TitleScreenUpdate();

	u8 num_alive = 0;

	// rotate update/draw order over [0..pmax]
	u8 start = first_frame_player;
	if(start > pmax)
		start = 0;

	for(u8 s=0; s<=pmax; s++){
		u8 p = start + s;
		if(p > pmax)
			p -= (pmax+1);

		last_pad[p] = pad[p];
		if(ptype & (1<<p))
			pad[p] = AIThink(p);
		else
			pad[p] = ReadJoypad(p);

		if(pstate[p] == STATE_DEAD)
			continue;

		if(pftime[p])
			pftime[p]--;

		if(pstate[p] == STATE_DYING){
			if(!pftime[p]){
				pftime[p] = STATE_DYING_DELAY;
				pframe[p]++;
				if(pframe[p] > LAST_DYING_FRAME){//done animating explosion?
					if(ptype&(1<<p)){//AI?
						pstate[p] = STATE_DEAD;
					}else{//player
						px[p] = py[p] = 0;//used for score text entry
						pftime[p] = 0;
						pframe[p] = 0;
						pstate[p] = STATE_HISCORE;
					}
				}else{
					pftime[p] = STATE_DYING_DELAY;
				}
			}
		}

		if(pstate[p] == STATE_HISCORE){
			// Check if this score actually qualifies
			if(HighScore(p,NULL,NULL) == 255){
				// no slot -> skip name entry
				pstate[p] = STATE_DEAD;
				continue;
			}

			// name entry controls
			if((pad[p] & BTN_START) && !(last_pad[p] & BTN_START)){
				// commit name + score
				pstate[p] = STATE_DEAD;
				HighScore(p, (u8*)(vram + 5 + (p*15)), NULL);
				continue;
			}else if(px[p] && (pad[p] & BTN_LEFT) && !(last_pad[p] & BTN_LEFT)){
				px[p]--;
			}else if(px[p] < 4 && (pad[p] & BTN_RIGHT) && !(last_pad[p] & BTN_RIGHT)){
				// restrict to 5 chars (0..4)
				px[p]++;
			}else if((pad[p] & BTN_UP) && !(last_pad[p] & BTN_UP)){
				u16 voff = 5 + (p*15) + px[p];
				u8 t = vram[voff];
				if(++t > LAST_NUM_TILE+RAM_TILES_COUNT)
					t = FIRST_ALPHA_TILE+RAM_TILES_COUNT;
				vram[voff] = t;
			}else if((pad[p] & BTN_DOWN) && !(last_pad[p] & BTN_DOWN)){
				u16 voff = 5 + (p*15) + px[p];
				u8 t = vram[voff];
				if(--t < FIRST_ALPHA_TILE+RAM_TILES_COUNT)
					t = LAST_NUM_TILE+RAM_TILES_COUNT;
				vram[voff] = t;
			}

			// optional: cleanup / blink cursor tiles here if you want

			continue;
		}
		num_alive++;

		u8 cx = px[p]>>3;
		u8 cy = py[p]>>3;
		/*if((IsSolidT(cx,cy+1) == 0)){//regardless of state, check for falling
			if((pstate[p]&127) == STATE_FLIP)
				pstate[p] ^= STATE_RIGHT;
			pstate[p] = STATE_FALLING | (pstate[p]&STATE_RIGHT);
			pftime[p] = 0;
			pframe[p] = FALLING_SPRITE;
			poffset[p] = 0;
		}
		*/

		if((pstate[p]&127) == STATE_FALLING){//outcomes: FALL(continued), IDLE, HANG, DEAD
			py[p]++;
			pframe[p] = FALLING_SPRITE;
			if((py[p]&7) == 0){//fell 1 tile height?
				cy++;
				if((IsSolidT(cx,cy+1) != 0) || (py[p] > (SCREEN_TILES_V-1)*8)){//hit ground?
					if(py[p] > (SCREEN_TILES_V-1)*8){//hit lava?
						pstate[p] = STATE_DYING;
						pframe[p] = FIRST_DYING_FRAME;
						continue;
					}
					pstate[p] = STATE_IDLE;//overriden below if a ledge is available
				}
				if(pstate[p] & STATE_RIGHT){
					if((IsSolidT(cx+1,cy) != 0)){//grab ledge we are facing
						pstate[p] = STATE_HANG|STATE_RIGHT;
						poffset[p] = 0;
					}
				}else{
					if((IsSolidT(cx-1,cy) != 0)){
						pstate[p] = STATE_HANG;
						poffset[p] = 0;
					}
				}
			}
		}

				if((pstate[p]&127) == STATE_HANG){//outcomes: HANG(continued), IDLE, FALL, JUMP, CLIMB UP
			// keep hang pose steady (no extra mini-animation)
			pframe[p] = LAST_HANG_SPRITE;

			// 1) ledge itself disappeared (block we're holding)
			if(pstate[p] & STATE_RIGHT){
				if(IsSolidT(cx+1,cy) == 0){
					if(IsSolidT(cx,cy+1) == 0){
						pstate[p] = STATE_FALLING|STATE_RIGHT;
						pframe[p] = FALLING_SPRITE;
					}else{
						pstate[p] = STATE_IDLE|STATE_RIGHT;
						pframe[p] = IDLE_SPRITE;
					}
					poffset[p] = 0;
					continue;
				}

				// 2) block fell ONTO our hands
				if(IsSolidT(cx+1,cy-1) != 0){
					if(IsSolidT(cx,cy+1) == 0){
						pstate[p] = STATE_FALLING|STATE_RIGHT;
						pframe[p] = FALLING_SPRITE;
					}else{
						pstate[p] = STATE_IDLE|STATE_RIGHT;
						pframe[p] = IDLE_SPRITE;
					}
					poffset[p] = 0;
					continue;
				}
			}else{
				// facing left

				// 1) ledge itself disappeared
				if(IsSolidT(cx-1,cy) == 0){
					if(IsSolidT(cx,cy+1) == 0){
						pstate[p] = STATE_FALLING;
						pframe[p] = FALLING_SPRITE;
					}else{
						pstate[p] = STATE_IDLE;
						pframe[p] = IDLE_SPRITE;
					}
					poffset[p] = 0;
					continue;
				}

				// 2) block fell ONTO our hands
				if(IsSolidT(cx-1,cy-1) != 0){
					if(IsSolidT(cx,cy+1) == 0){
						pstate[p] = STATE_FALLING;
						pframe[p] = FALLING_SPRITE;
					}else{
						pstate[p] = STATE_IDLE;
						pframe[p] = IDLE_SPRITE;
					}
					poffset[p] = 0;
					continue;
				}
			}

			// grace window: hang for a few frames without reacting to input
			if(poffset[p] < 6){
				poffset[p]++;
				continue;
			}

			// input handling once fully settled on the ledge
			if(pad[p] & BTN_DOWN){
				if(IsSolidT(cx,cy+1) != 0){
					if(pstate[p] & STATE_RIGHT)
						pstate[p] = STATE_IDLE|STATE_RIGHT;
					else
						pstate[p] = STATE_IDLE;
				}else{
					if(pstate[p] & STATE_RIGHT)
						pstate[p] = STATE_FALLING|STATE_RIGHT;
					else
						pstate[p] = STATE_FALLING;
				}
				poffset[p] = 0;
				continue;
			}else if(pad[p] & BTN_UP){
				if(pstate[p] & STATE_RIGHT)
					pstate[p] = STATE_CLIMB_U|STATE_RIGHT;
				else
					pstate[p] = STATE_CLIMB_U;
				poffset[p] = 0;
				continue;
			}else if(pad[p] & BTN_LEFT){
				// push off from a right-facing hang: jump LEFT
				if(pstate[p] & STATE_RIGHT){
					pstate[p] = STATE_JUMP;
					pframe[p] = FIRST_JUMP_SPRITE;
					pftime[p] = 0;
					poffset[p] = 0;
					pjump_startx[p] = (s16)px[p];
					continue;
				}
			}else if(pad[p] & BTN_RIGHT){
				// push off from a left-facing hang: jump RIGHT
				if(!(pstate[p] & STATE_RIGHT)){
					pstate[p] = STATE_JUMP|STATE_RIGHT;
					pframe[p] = FIRST_JUMP_SPRITE;
					pftime[p] = 0;
					poffset[p] = 0;
					pjump_startx[p] = (s16)px[p];
					continue;
				}
			}
		}
		if((pstate[p]&127) == STATE_FLIP){//outcomes: FLIP(continued), IDLE, FALLING(handled above)
			if(!pftime[p]){
				pstate[p] ^= STATE_RIGHT;
				pstate[p] ^= STATE_FLIP;
			}
			pframe[p] = IDLE_SPRITE;
			continue;		
		}

		if((pstate[p]&127) == STATE_IDLE){//outcomes: IDLE(continue), FLIP, HOP, CLIMB_U, CLIMB_D, FALLING(handled above)
			pframe[p] = 32;
			//pftime[p] = 0;
			if(!IsSolidT(cx,cy+1)){
				pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_FALLING;
				pftime[p] = 0;
				continue;
			}
			if((pad[p] & BTN_UP)){
				if(pstate[p] & STATE_RIGHT){
					if((IsSolidT(cx+1,cy) != 0) && (IsSolidT(cx+1,cy-1) == 0)){//climb up
						pstate[p] = STATE_HANG|STATE_RIGHT;
						continue;
					}//else nothing to grab
				}else{
					if((IsSolidT(cx-1,cy) != 0) && (IsSolidT(cx-1,cy-1) == 0)){
						pstate[p] = STATE_HANG;
						continue;
					}
				}
			}else if((pad[p] & BTN_DOWN) && !(last_pad[p] & BTN_DOWN)){
				// Drop from top to ledge hang (one-shot CLIMB_D)
				if(pstate[p] & STATE_RIGHT){
					if(IsSolidT(cx-1,cy+1) == 0){
						pstate[p]   = STATE_CLIMB_D | STATE_RIGHT;
						poffset[p]  = NUM_CLIMB_SPRITES-1;
						pframe[p]   = FIRST_CLIMB_SPRITE + poffset[p];
						continue;
					}
				}else{
					if(IsSolidT(cx+1,cy+1) == 0){
						pstate[p]   = STATE_CLIMB_D;
						poffset[p]  = NUM_CLIMB_SPRITES-1;
						pframe[p]   = FIRST_CLIMB_SPRITE + poffset[p];
						continue;
					}
				}
			}
			if((pad[p] & BTN_LEFT)){
				if(pstate[p] & STATE_RIGHT){
					pftime[p] = STATE_FLIP_DELAY;
					pstate[p] = STATE_FLIP|STATE_RIGHT;
				}else{//already facing left
					if((IsSolidT(cx-1,cy) == 0)){//can move left?
						poffset[p] = 0;
						if((IsSolidT(cx-1,cy+1) == 0)){//nothing to run on?
							pstate[p] = STATE_HOP;
							pframe[p] = FIRST_HOP_SPRITE;
							//pftime[p] = STATE_HOP_DELAY-1;
						}else{//run on ground
							pstate[p] = STATE_RUN;
							pframe[p] = FIRST_RUN_SPRITE;
							//pftime[p] = STATE_RUN_DELAY-1;
						}
					}
				}
				continue;
			}else if((pad[p] & BTN_RIGHT)){
				if(pstate[p] & STATE_RIGHT){//already facing right
					if((IsSolidT(cx+1,cy) == 0)){//can move right?
						poffset[p] = 0;
						if((IsSolidT(cx+1,cy+1) == 0)){//nothing to run on?
							pstate[p] = STATE_HOP|STATE_RIGHT;
							pframe[p] = FIRST_HOP_SPRITE;
							//pftime[p] = STATE_HOP_DELAY-1;
						}else{//run on ground
							pstate[p] = STATE_RUN|STATE_RIGHT;
							pframe[p] = FIRST_RUN_SPRITE;
							//pftime[p] = STATE_RUN_DELAY-1;
						}
					}
				}else{
					pftime[p] = STATE_FLIP_DELAY;
					pstate[p] = STATE_FLIP;
				}
				continue;
			}

		}

		if((pstate[p]&127) == STATE_RUN){//outcomes: RUN(continued), IDLE, FALLING(handled above)
			if(!pftime[p]){
				pftime[p] = STATE_RUN_DELAY;
				poffset[p]++;
				if(pstate[p] & STATE_RIGHT){
					px[p]++;
				}else{
					px[p]--;
				}
				if((px[p]&7) == 0){//moved 1 tile?
					cx = px[p]>>3;
					//pframe[p] = FIRST_RUN_SPRITE;
					//pftime[p] = STATE_RUN_DELAY;
					poffset[p] = 0;
					if((pstate[p] & STATE_RIGHT)){
						if(!(pad[p] & BTN_RIGHT) || (IsSolidT(cx+1,cy))){//stopped running or hit wall?
							pstate[p] = STATE_IDLE|STATE_RIGHT;
						}else{
							if(!IsSolidT(cx+1,cy+1)){//hop over a hole?
								pframe[p] = FIRST_HOP_SPRITE;
								pstate[p] = STATE_HOP|STATE_RIGHT;
								pftime[p] = STATE_HOP_DELAY;
							}else{//normal run
								pframe[p] = FIRST_RUN_SPRITE;
								pstate[p] = STATE_RUN|STATE_RIGHT;
								pftime[p] = STATE_RUN_DELAY;
							}
						}
					}else{
						if(!(pad[p] & BTN_LEFT) || (IsSolidT(cx-1,cy))){
							pstate[p] = STATE_IDLE;
						}else{
							if(!IsSolidT(cx-1,cy+1)){//hop over a hole?
								pframe[p] = FIRST_HOP_SPRITE;
								pstate[p] = STATE_HOP;
								pftime[p] = STATE_HOP_DELAY;
							}else{//normal run
								pframe[p] = FIRST_RUN_SPRITE;
								pstate[p] = STATE_RUN;
								pftime[p] = STATE_RUN_DELAY;
							}
						}
					}
					if(!IsSolidT(cx,cy+1)){
						pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_FALLING;
						pftime[p] = 0;
					}
					continue;
				}
			}
			pframe[p] = FIRST_RUN_SPRITE+poffset[p];
			if(pframe[p] > LAST_RUN_SPRITE)
				pframe[p] = LAST_RUN_SPRITE;
		}

		if((pstate[p]&127) == STATE_CLIMB_U){//outcomes: CLIMB_U(continued), CLIMB_D, IDLE(on top), FALLING
			pframe[p] = FIRST_CLIMB_SPRITE+poffset[p];
			if(pframe[p] > LAST_CLIMB_SPRITE)
				pframe[p] = LAST_CLIMB_SPRITE;

			if(pstate[p] & STATE_RIGHT){
				if(IsSolidT(cx+1,cy-1)){//a new block fell so we can't climb?
					if(pframe[p] < 5){//not squashed, but must fall
						pstate[p] = STATE_FALLING|STATE_RIGHT;
						pframe[p] = FALLING_SPRITE;
					}else{//squashed
						pstate[p] = STATE_DYING;
						pframe[p] = FIRST_DYING_FRAME;
					}
					poffset[p] = 0;
					continue;
				}
			}else{
				if(IsSolidT(cx-1,cy-1)){
					if(pframe[p] < 5){
						pstate[p] = STATE_FALLING;
						pframe[p] = FALLING_SPRITE;
					}else{
						pstate[p] = STATE_DYING;
						pframe[p] = FIRST_DYING_FRAME;
					}
					poffset[p] = 0;
					continue;
				}
			}

			if(pad[p] & BTN_DOWN){
				pstate[p] = STATE_CLIMB_D;
				//pframe[p] = FIRST_CLIMB_SPRITE+poffset[p];
				continue;
			}else{
				poffset[p]++;
				if(poffset[p] >= NUM_CLIMB_SPRITES){
					poffset[p] = 0;
					py[p] -= 8;
					if(pstate[p] & STATE_RIGHT){
						px[p] += 8;
						pstate[p] = STATE_IDLE|STATE_RIGHT;
					}else{
						px[p] -= 8;
						pstate[p] = STATE_IDLE;
					}
				}
			}
		}else if((pstate[p]&127) == STATE_CLIMB_D){//outcomes: CLIMB_D(continued), CLIMB_U, HANG

	pframe[p] = FIRST_CLIMB_SPRITE + poffset[p];
	if(pframe[p] < FIRST_CLIMB_SPRITE)
		pframe[p] = FIRST_CLIMB_SPRITE;
	if(pframe[p] > LAST_CLIMB_SPRITE)
		pframe[p] = LAST_CLIMB_SPRITE;

	// Squash checks unchanged
	if(pstate[p] & STATE_RIGHT){
		if(IsSolidT(cx,cy)){ // new block fell where we're climbing
			if(pframe[p] > LAST_CLIMB_SPRITE-5){
				pstate[p] = STATE_FALLING|STATE_RIGHT;
				pframe[p] = FALLING_SPRITE;
			}else{
				pstate[p] = STATE_DYING;
				pframe[p] = FIRST_DYING_FRAME;
			}
			poffset[p] = 0;
			continue;
		}
	}else{
		if(IsSolidT(cx,cy)){
			if(pframe[p] < LAST_CLIMB_SPRITE-5){
				pstate[p] = STATE_FALLING;
				pframe[p] = FALLING_SPRITE;
			}else{
				pstate[p] = STATE_DYING;
				pframe[p] = FIRST_DYING_FRAME;
			}
			poffset[p] = 0;
			continue;
		}
	}

	// Allow abort back to climbing up
	if(pad[p] & BTN_UP){
		pstate[p] = STATE_CLIMB_U;
		// keep current poffset so we blend nicely
		continue;
	}

	// Normal downward progression
	if(poffset[p] > 0){
		poffset[p]--;
	}

	// When we've walked all the way down the edge, snap into HANG exactly once
	if(poffset[p] == 0){
		py[p]     += 8;
		if(pstate[p] & STATE_RIGHT){
			px[p]    -= 8;
			pstate[p] = STATE_HANG | STATE_RIGHT;
		}else{
			px[p]    += 8;
			pstate[p] = STATE_HANG;
		}
		// Start HANG in its final pose so it doesn't "re-animate"
		poffset[p] = 6; // same max used in HANG clamp
		continue;
	}
}else if((pstate[p]&127) == STATE_HOP){
			if(!pftime[p]){
				pftime[p] = STATE_HOP_DELAY;
				poffset[p]++;
				pframe[p]++;
				if(pframe[p] > LAST_HOP_SPRITE)
					pframe[p] = LAST_HOP_SPRITE;


				if(pstate[p] & STATE_RIGHT){
					px[p]++;
				}else{
					px[p]--;
				}
			}

			if(poffset[p] == 7){
				if(pstate[p] & STATE_RIGHT){
					if(IsSolidT(cx+1,cy)){
						pstate[p] = STATE_HANG|STATE_RIGHT;
						poffset[p] = 0;
					}
				}else{
					if(IsSolidT(cx-1,cy)){
						pstate[p] = STATE_HANG;
						poffset[p] = 0;
					}
				}
			}else if(poffset[p] == 8){
				poffset[p] = 0;
				if(IsSolidT(cx,cy+1)){
					pframe[p] = IDLE_SPRITE;
					if(pstate[p] & STATE_RIGHT){
						pstate[p] = STATE_IDLE|STATE_RIGHT;
					}else{
						pstate[p] = STATE_IDLE;
					}
				}else{
					pframe[p] = FALLING_SPRITE;
					if(pstate[p] & STATE_RIGHT){
						pstate[p] = STATE_FALLING|STATE_RIGHT;
					}else{
						pstate[p] = STATE_FALLING;
					}
				}
			}
		}else if((pstate[p]&127) == STATE_JUMP){//outcomes: JUMP(continued), HANG, FALLING
			if(!pftime[p]){
				poffset[p]++;
				pftime[p] = STATE_JUMP_DELAY;
				pframe[p]++;
				if(pframe[p] > LAST_JUMP_SPRITE)
					pframe[p] = LAST_JUMP_SPRITE;

				// horizontal motion: 1px per step, same speed as RUN
				if(pstate[p] & STATE_RIGHT)
					px[p]++;
				else
					px[p]--;

				// distance from where the leap started (avoid re-grabbing original wall)
				s16 dx = (s16)px[p] - pjump_startx[p];
				if(dx < 0)
					dx = -dx;

				// only check for a new ledge once we've moved at least 8px away
				// and are aligned to the 8px tile grid
				if(dx >= 8 && ((px[p] & 7) == 0)){
					u8 cx2 = px[p] >> 3;
					u8 cy2 = py[p] >> 3;

					if(pstate[p] & STATE_RIGHT){
						// look at wall 1 tile ahead to the right
						if(cx2+1 < (SCREEN_TILES_H-1) && IsSolidT(cx2+1,cy2)){
							pstate[p] = STATE_HANG|STATE_RIGHT;
							poffset[p] = 0;
						}
					}else{
						// look at wall 1 tile ahead to the left
						if(cx2 > 1 && IsSolidT(cx2-1,cy2)){
							pstate[p] = STATE_HANG;
							poffset[p] = 0;
						}
					}
				}
			}

			// if we never grabbed anything after ~3 tiles worth of motion, end the leap
			if(poffset[p] >= 24 && ((pstate[p]&127) == STATE_JUMP)){
				poffset[p] = 0;
				cx = px[p] >> 3;
				cy = py[p] >> 3;

				if(IsSolidT(cx,cy+1)){
					pframe[p] = IDLE_SPRITE;
					if(pstate[p] & STATE_RIGHT)
						pstate[p] = STATE_IDLE|STATE_RIGHT;
					else
						pstate[p] = STATE_IDLE;
				}else{
					pframe[p] = FALLING_SPRITE;
					if(pstate[p] & STATE_RIGHT)
						pstate[p] = STATE_FALLING|STATE_RIGHT;
					else
						pstate[p] = STATE_FALLING;
				}
			}
		}}
	for(u8 p=0; p<=pmax; p++){
		if(pstate[p] == STATE_DEAD)
			continue;
		s8 xoff = 0;
		s8 yoff = 0;
		if(((pstate[p]&127) == STATE_CLIMB_U)){
			if(pstate[p] & STATE_RIGHT)
				xoff = pgm_read_byte(&climb_xoff[poffset[p]]);
			else
				xoff = -pgm_read_byte(&climb_xoff[poffset[p]]);
			yoff = pgm_read_byte(&climb_yoff[poffset[p]]);
		}else if(((pstate[p]&127) == STATE_CLIMB_D)){
			if(pstate[p] & STATE_RIGHT)
				xoff = -pgm_read_byte(&climb_xoff[poffset[p]]);
			else
				xoff = pgm_read_byte(&climb_xoff[poffset[p]]);
			yoff = -pgm_read_byte(&climb_yoff[poffset[p]]);
		}else if(((pstate[p]&127) == STATE_HOP)){
			u8 idx = poffset[p];
			if(idx >= NUM_HOP_STEPS)
				idx = NUM_HOP_STEPS-1;

			// vertical arc only
			yoff = (s8)pgm_read_byte(&hop_yoff[idx]);

			// optional: sprite frame from table instead of linear
			// pframe[p] = FIRST_HOP_SPRITE + pgm_read_byte(&hop_frame[idx]);
		}else if(((pstate[p]&127) == STATE_JUMP)){
			u8 idx = poffset[p];
			if(idx >= NUM_JUMP_STEPS)
				idx = NUM_JUMP_STEPS-1;

			// vertical arc for leap
			yoff = (s8)pgm_read_byte(&jump_yoff[idx]);
		}
		SetSprite(px[p]+xoff,py[p]+yoff,pframe[p]+(p*48),(pstate[p]&STATE_RIGHT)?0:SPRITE_FLIP_X);
	//	if(((pstate[p]&127) == STATE_CLIMB_D))
	//		WaitVsync(2);
	}

	// next frame starts from next player
	first_frame_player = start + 1;
	if(first_frame_player > pmax)
		first_frame_player = 0;

	debug_pstate();
	return num_alive;
}


void SpiRamDebug(){
/*
	ClearVram();
	while(1){
		WaitVsync(1);
		last_pad[0] = pad[0];
		pad[0] = ReadJoypad(0);
		if(pad[0] & BTN_UP){
			if(up_count < 10)
				up_count++;
		}else
			up_count = 0;
	}
*/
}

u32 SpiRamCopyByIndex(u32 dst, u8 src, char *buf){
//static u8 py = 1;
	u32 soff = SpiRamReadU32(0, src*4);//get the SD offset to data(as sector counts due to padding option in dconvert)
	u32 send = SpiRamReadU32(0, (src+1)*4);//get the next directory entry to determine the length
	u32 num_sectors = (send-soff);
//TorPrintInt(4,py++,src);
//TorPrintInt(4,py++,num_sectors);
//TorPrintInt(4,py++,soff);
//TorPrintInt(4,py++,send);




//u16 eoff = 0;
	FS_Set_Pos(&sd_struct, (u32)(soff*512UL));

	while(num_sectors--){
		FS_Read_Sector(&sd_struct);//load 512 bytes into buf
		FS_Next_Sector(&sd_struct);
		//src += 512UL;
		SpiRamSeqWriteStart((dst>>16UL)&0xFF, (u16)(dst&0xFFFF));
		for(u16 i=0;i<512;i++){//write sector bytes to SPI RAM
			SpiRamSeqWriteU8(buf[i]);
		//	if(eoff < 2048)
		//		WriteEeprom(eoff++, buf[i]);
		}
