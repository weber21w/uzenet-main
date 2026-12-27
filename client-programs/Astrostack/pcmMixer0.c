#include "AstroPile.h"


void AddParticle(u8 x, u8 y, u8 style, u8 life){
	u8 low = 0;
	u8 mag = 255;
	for(u8 i=1;i<MAX_PARTICLES;i++){
		if(particles[i].time < mag){//found a particle that has been around longer/closer to death
			mag = particles[i].time;
			low = i;
		}
	}
	particles[low].x = x;
	particles[low].y = y;
	particles[low].time = life;
	particles[low].type = style;
}


void ProcessParticles(){
	sprite_count = 0;
	for(u8 i=0; i<MAX_SPRITES; i++)//hide all sprites
		sprites[i].x = TILE_WIDTH*SCREEN_TILES_H;
	
	for(u8 i=0; i<MAX_PARTICLES; i++){
		if(!particles[i].type)
			continue;
		if(!particles[i].time){
			particles[i].type = 0;//turn off
			continue;
		}else{
			particles[i].time--;
			if((global_frame & 3) == 3)
				particles[i].y--;
		}
		sprites[sprite_count].x = particles[i].x;
		sprites[sprite_count].y = particles[i].y;
		//if(particles[i].type < 16)
			sprites[sprite_count].tileIndex = particles[i].type;
		sprites[sprite_count++].flags = 0;
		
	}
}


static void FillVram(u8 t){
	for(u16 i=0;i<VRAM_SIZE;i++)
		vram[i] = t;
}


static void AS_TriggerFx(u8 patch){//use the 5th channel exclusively to allow music(uses 1-4) to be uninterrupted
TriggerFx(patch,255,1);return;
	Track* track=&tracks[4];
	tracks[4].flags|=TRACK_FLAGS_PRIORITY;
	track->patchCommandStreamPos = NULL;
	TriggerCommon(track,patch,255,80);
	track->flags|=TRACK_FLAGS_PLAYING;

}


static void ResetSprites(){
	for(u8 i=0; i<MAX_SPRITES; i++)
		sprites[i].x = SCREEN_TILES_H*8;
	sprite_count = 0;
}


static void SetSprite(s16 x, s16 y, u8 t, u8 f){
	if(x < 0 || y < 0 || x >= (SCREEN_TILES_H*TILE_WIDTH) || y >= (SCREEN_TILES_V*TILE_WIDTH))
		return;

	if(sprite_count == MAX_SPRITES)
		return;//dbf();
	sprites[sprite_count].x = x;
	sprites[sprite_count].y = y;
	sprites[sprite_count].tileIndex = t;
	sprites[sprite_count++].flags = f;
}


const char uzebox_string[] PROGMEM = "UZEBOX";

static void Intro(){
#ifdef FASTDEBUG
return;
#endif

	for(u8 i=0;i<6;i++){//for each letter
		for(u8 j=0;j<12;j++){//slide down towards center
			for(u8 k=0;k<12;k++){//blank out trail
				SetTile(9+(i*2),k,BLACK_TILE);
				SetTile(10+(i*2),k,BLACK_TILE);
			}
			DrawBigChar(9+(i*2),j,pgm_read_byte(&uzebox_string[i]));
			WaitVsync(1);
		}
	}

	FadeIn(9,true);
	WaitVsync(60);
	FadeOut(1,true);
	FillVram(BLACK_TILE+RAM_TILES_COUNT);
	DrawBigString(2,4 ,PSTR("SOURCE CODE"));
	DrawBigString(2,6 ,PSTR("   GPL 3"));
	DrawBigString(2,10,PSTR("SFX GFX MUSIC"));
	DrawBigString(2,12,PSTR("  CC SA 4"));
	DrawBigString(2,20,PSTR(" LEE WEBER"));
	DrawBigString(2,22,PSTR("   2017"));
	FadeIn(2,true);
	WaitVsync(180);
	FadeOut(2,true);
	FadeIn(3,false);
	for(u16 i=0; i<VRAM_SIZE; i++)
		vram[i] = 0;
}

static u8 UzenetConnect(){
	WaitVsync(60);
	return 0;
}

static u8 UzenetMenu(){
	FadeIn(1,false);
	FillVram(BLACK_TILE+RAM_TILES_COUNT);
	DrawBigString(9,2,PSTR("UZENET"));
	DrawBigString(5,6,PSTR("CONNECTING"));
	u8 r = UzenetConnect();
	r = 1;
	if(r){
		for(u8 i=0;i<SCREEN_TILES_H;i++){
			SetTile(i,6,BLACK_TILE);
			SetTile(i,7,BLACK_TILE);
		}
		DrawBigString(8,6,PSTR("ERROR"));
		DrawBigChar(20,6,'0'+r);
		DrawBigString(2,13,	PSTR(" RUN ESP8266"));
		DrawBigString(2,15,	PSTR("SETUP UTILITY"));
		while(1){
			WaitVsync(1);
			if(p[0].padState & BTN_START && !(p[0].oldPadState & BTN_START))
				return r;
		}
	}else{
		DrawBigString(5,6,PSTR("CONNECTED["));
		u8 cursorpos = 1;
		u8 playerpos = 0;
		u8 totalplayers = 5;
		
		while(1){
			WaitVsync(1);
		
			if((p[0].padState & BTN_UP) && !(p[0].oldPadState & BTN_UP))
				cursorpos--;
			else if((p[0].padState & BTN_DOWN) && !(p[0].oldPadState & BTN_DOWN))
				cursorpos++;
			if(cursorpos == 4)
				cursorpos = 1;
			else if(cursorpos < 1)
				cursorpos = 3;
		
			for(u8 i=14; i<SCREEN_TILES_V; i++){
				SetTile(1,i,BLACK_TILE);
				SetTile(2,i,BLACK_TILE);
			}
			DrawBlock(1,12+(cursorpos*2),BLOCK_RED);

			
			DrawBigString(1,10,PSTR("CHOOSE PLAYER"));
			DrawBigString(3,14,PSTR("D3THADD3R"));
			DrawBigString(3,16,PSTR("EASY CPU"));
			DrawBigString(3,18,PSTR("GOOD CPU"));
			DrawBigString(3,20,PSTR("ARTCFOX"));
			if(totalplayers > playerpos+4)
				DrawBigString(3,22,PSTR("\\MORE^"));
		}
	}
	while(1);
	return 0;
}

static void TitleScreen(){
TITLE_SCREEN_TOP:
	ResetSprites();
	for(u8 y=0;y<10;y++){//TODO JUST ADD OFFSETS TO CONST DATA
		for(u8 x=0;x<22;x++){
			u8 t = pgm_read_byte(&title_map[(y*22)+x+2]);
			t += 163;
			//t += sizeof(rom_tiles)/64;
			SetTile(x+4,y+3,t);
		}
	}
/*	
	for(u8 i=0;i<sizeof(title_star_effect_pos)/2;i+=2){//set up for the ram tile effect
		u8 x = pgm_read_byte(&title_star_effect_pos[i+0]);
		u8 y = pgm_read_byte(&title_star_effect_pos[i+1]);
		u8 off = (y*VRAM_TILES_H)+x;
		vram[off++] = 0;
		vram[off++] = 1;
		off += VRAM_TILES_H-2;
		vram[off++] = 2;
		vram[off++] = 3;
	}
*/
/*
	FillVram(BLACK_TILE+RAM_TILES_COUNT);
	for(u8 i=0;i<sizeof(title_block_coords);i+=2)
		DrawBlock(pgm_read_byte(&title_block_coords[i]),pgm_read_byte(&title_block_coords[i+1]),BLOCK_STAR);
*/
	u8 cursorpos = 1;
	u8 stars_x[3] = {2,5,7};
	u8 stars_y[3] = {2,3,6};
	
StartSong(Song1);

	while(1){
		for(u8 i=0;i<64*3;i++)
			ram_tiles[i] = 0;
		for(u8 i=0;i<3;i++){
			if(stars_x[i])
				stars_x[i]--;
			else
				stars_x[i] = 7;
			if(stars_y[i])
				stars_y[i]--;
			else
				stars_y[i] = 7;
			ram_tiles[(stars_y[i]*8)+stars_y[i]] = 255;
		}
		DrawBigString(9,20,PSTR("SINGLE"));
		DrawBigString(9,22,PSTR("VERSUS"));
		DrawBigString(9,24,PSTR("UZENET"));
		for(u8 i=20;i<SCREEN_TILES_V;i++){
			SetTile(7,i,BLACK_TILE);
			SetTile(8,i,BLACK_TILE);
		}

		if((p[0].padState & BTN_UP) && !(p[0].oldPadState & BTN_UP))
			cursorpos--;
		else if((p[0].padState & BTN_DOWN) && !(p[0].oldPadState & BTN_DOWN))
			cursorpos++;
		if(cursorpos == 4)
			cursorpos = 1;
		else if(cursorpos < 1)
			cursorpos = 3;

		DrawBlock(7,18+(cursorpos*2),BLOCK_BLUE);
//p[0].padState = BTN_START;
		if((p[0].padState & BTN_START) && !(p[0].oldPadState & BTN_START)){
			if(cursorpos == 2 && (DetectControllers() & 0b00001100) != 0b00000100){//cannot play 2 player game without a second controller
				AS_TriggerFx(1);
			}else{
				FadeOut(2,true);
				if(cursorpos == 1){//single
					return;
				}else if(cursorpos == 2){//vs
					return;
				}else{//uzenet
					if(UzenetMenu())
						return;
					goto TITLE_SCREEN_TOP;
				}
			}
		}
		WaitVsync(1);
	}
}


static void VsyncHook(){
	u16 buttons = 0;
	for(u8 i=0; i<MAX_PLAYERS; i++){

		if(!p[i].network_state){
			buttons = ReadJoypad(i);
		}else{//check the data stream for input from the remote side

			buttons = ai[i].padState;//HACK FOR AI!!!!!!!!

		}
		p[i].oldPadState = p[i].padState;
		p[i].padState = (buttons & 0xFFFF);
		
		if((buttons & BTN_SL) || (buttons & BTN_Y))
			p[i].padState |= BTN_Y;//this fits within 8 bits, BTN_SL does not
		if((buttons & BTN_SR) || (buttons & BTN_B))
			p[i].padState |= BTN_B;//this fits within 8 bits, BTN_SR does not
	}
	
}


static u8 PauseMenu(){
	return 0;
}

#define FIRST_BORDER_TILE 36

static void FillScreenPattern(){//return;
	u8 x = 0;
	u8 y = 0;
	u8 t = 0;
	u8 drew = 0;

	do{
		drew = 0;
		t = (FIRST_BORDER_TILE+8)-1;
		for(u8 i=y; i<y+4; i++){
			for(u8 j=x; j<x+2; j++){
				t++;
				if(j >= SCREEN_TILES_H || i >= SCREEN_TILES_V)
					continue;
				drew = 1;
				SetTile(j,i,t);
			}
		}
		x += 2;
		if(x >= SCREEN_TILES_H){
			x = 0;
			y += 4;
		}
	}while(drew);
}


void DrawRectangle(u8 x, u8 y, u8 w, u8 h, u8 t){
	for(u8 i=y; i<y+h; i++)
		for(u8 j=x; j<x+w; j++)
			SetTile(j,i,t);
}
void DrawFrame(u8 x, u8 y, u8 w, u8 h){
	w--;h--;
	DrawRectangle(x,y,w,h,FIRST_BORDER_TILE);

	for(u8 i=1; i<w; i++){//draw horizontal lines
		if(x+i >= SCREEN_TILES_H)
			break;

		if(y+0 < SCREEN_TILES_V )
			SetTile(x+i,y+0,FIRST_BORDER_TILE+7);
		if(y+h < SCREEN_TILES_V )
			SetTile(x+i,y+h,FIRST_BORDER_TILE+7);

	}

	for(u8 i=1; i<h; i++){//draw vertical lines
		if(y+i >= SCREEN_TILES_V)
			break;

		if(x+0 < SCREEN_TILES_H )
			SetTile(x+0,y+i,FIRST_BORDER_TILE+5);
		if(x+w < SCREEN_TILES_H )
			SetTile(x+w,y+i,FIRST_BORDER_TILE+6);

	}

	if(x+0 < SCREEN_TILES_H && y+0 < SCREEN_TILES_V)//top left corner
		SetTile(x+0,y+0,FIRST_BORDER_TILE+1);
	if(x+w < SCREEN_TILES_H && y+0 < SCREEN_TILES_V)//top right corner
		SetTile(x+w,y+0,FIRST_BORDER_TILE+2);
	if(x+0 < SCREEN_TILES_H && y+h < SCREEN_TILES_V)//bottom left corner
		SetTile(x+0,y+h,FIRST_BORDER_TILE+3);
	if(x+w < SCREEN_TILES_H && y+h < SCREEN_TILES_V)//bottom right corner
		SetTile(x+w,y+h,FIRST_BORDER_TILE+4);
}


static void DrawClearBlockGrid(u8 x, u8 y, u8 i){
	if(y == 0)
		return;
	//TODO NO NEED FOR BOUNDS CHECK???
	u8 b = p[i].well[(y*WELL_WIDTH)+x];
	x <<= 1;//convert to vram coords
	x += (i?15:2);//add border offset
	y<<= 1;//convert to vram coords
	if(b & HALFSTEP)
		y++;
	u16 voff = (y*VRAM_TILES_H)+x;
	vram[voff++]	= BLACK_TILE+RAM_TILES_COUNT;
	vram[voff]		= BLACK_TILE+RAM_TILES_COUNT;
	voff += VRAM_TILES_H-1;
	vram[voff++]	= BLACK_TILE+RAM_TILES_COUNT;
	vram[voff]		= BLACK_TILE+RAM_TILES_COUNT;
	
}


static void DrawBlockGrid(u8 x, u8 y, u8 i){
	if(y == 0)
		return;
	//TODO NO NEED FOR BOUNDS CHECK??
	u8 b = p[i].well[(y*WELL_WIDTH)+x];
	x <<= 1;
	x += (i?15:2);
	y <<= 1;
	if(b & HALFSTEP)
		y++;
	
	b &= 0x0F;//strip flags
	
	u16 voff = (y*VRAM_TILES_H)+x;

	if(b){
		b--;
		u8 toff = (b<<2)+RAM_TILES_COUNT;
		vram[voff++]	= toff++;
		vram[voff]		= toff++;
		voff += VRAM_TILES_H-1;
		vram[voff++]	= toff++;
		vram[voff]		= toff;
	}else{
		vram[voff++]	= BLACK_TILE+RAM_TILES_COUNT;
		vram[voff]		= BLACK_TILE+RAM_TILES_COUNT;
		voff += VRAM_TILES_H-1;
		vram[voff++]	= BLACK_TILE+RAM_TILES_COUNT;
		vram[voff]		= BLACK_TILE+RAM_TILES_COUNT;
	}
}


static void DrawBlock(s8 x, s8 y, u8 b){

	if(b & HALFSTEP)
		y++;

	if(x >= SCREEN_TILES_H || y >= SCREEN_TILES_V || y < 1)
		return;
	u16 voff = (y*VRAM_TILES_H)+x;

//	if(voff < VRAM_TILES_H)//the top and bottom are both inside the top two rows we don't want to draw over
	//	return;
	
	b &= 0x0F;//strip flags
	
	if(b){
		b--;
		u8 toff = (b<<2)+RAM_TILES_COUNT;

		if(voff >= VRAM_TILES_H*2){//don't draw piece preview over the border
			vram[voff++] = toff++;
			vram[voff] = toff++;
			voff += VRAM_TILES_H-1;
		}else{
			toff += 2;
			voff += VRAM_TILES_H;
		}
		vram[voff++] = toff++;
		vram[voff] = toff;
	}else{
		if(voff >= VRAM_TILES_H*2){
			vram[voff++] = BLACK_TILE+RAM_TILES_COUNT;
			vram[voff] = BLACK_TILE+RAM_TILES_COUNT;
			voff += VRAM_TILES_H-1;
		}else
			voff += VRAM_TILES_H;
		
		vram[voff++] = BLACK_TILE+RAM_TILES_COUNT;
		vram[voff] = BLACK_TILE+RAM_TILES_COUNT;
	}
}


u8 ProcessGravity(u8 i){
	u8 moved = 0;
	u8 off;

	for(u8 x=0;x<WELL_WIDTH;x++){
		off = (WELL_SIZE-WELL_WIDTH)+x;//start at the lowest left block
		for(u8 y=WELL_HEIGHT-1;y>0;y--){
			u8 t = p[i].well[off];//what piece is here?
			if(!t){//empty, something above could fall here
				t = p[i].well[(off-WELL_WIDTH)];//what is above?
				if(t){//something!
					moved++;

					DrawClearBlockGrid(x,y-1,i);//blank out the old position
					if(t & HALFSTEP){//was half way there already, put it in the open spot
						p[i].well[off] = (p[i].well[off-WELL_WIDTH]&(0x0F|SCORE));//drop the HALFSTEP, since it is taking a new spot. Keep the score in case it is a falling star(which needs to disappear after)
						p[i].well[off-WELL_WIDTH] = 0;
						DrawBlockGrid(x,y+0,i);//draw it in the new position
						
					}else{//this block still has to go through the half step phase before it enters this location
						p[i].well[off-WELL_WIDTH] |= HALFSTEP;
						DrawBlockGrid(x,y-1,i);//draw it in the new position
					}
				//	break;//only drop 1 block per column, per tick. Looks a little nicer, and makes worst case scenarios cheaper.
				}//else an empty space above an empty space, which doesn't mean there isn't something further up
			}
			off -= WELL_WIDTH;
		}
	}
	return moved;
}


static void SpawnNewPiece(u8 i){
	p[i].x = 2;
	p[i].y = 0;
	p[i].blocks[0] = p[i].next[0];
	p[i].blocks[1] = p[i].next[1];
	GetPrngNumber(p[i].lfsr);//set our existing value from last random usage
	p[i].next[0] = pgm_read_byte(&spawn_pile[GetPrngNumber(0)%sizeof(spawn_pile)]);
	p[i].next[1] = pgm_read_byte(&spawn_pile[GetPrngNumber(0)%sizeof(spawn_pile)]);
	p[i].lfsr = GetPrngNumber(0);//get a new value, this method makes the generated pieces the same for both player regardless of how long the game goes(no other use of random)
	p[i].r = 0;
	DrawPreview(i);
}

static u8 ProcessScoring(u8 i){
	u8 off = WELL_WIDTH;//first row is not visible
	u8 left,right,t;
	u8 leftpos=0,rightpos=0;
	s16 numscores = 0;
	u8 icon_x = 255;
	u8 icon_y = 255;

	//scan horizontally
	for(u8 y=1; y<WELL_HEIGHT; y++){
		left = right = 255;//clear the markers for a new row
		for(u8 x=0; x<WELL_WIDTH; x++){
			t = p[i].well[off++]&0x0F;//drop any flags
			if(t || right != 255){
				if(left == 255){//we must find a left score marker first
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is a score marker
						left = t;//store it
						leftpos = x;
					}
				}else if(right == 255){//once we have a left, we must find a right
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is  not a star or anything else, this can make or break the score
						if(t != left){//we found a different color marker, so everything to the left is not a score. start a new scan from here
							left = t;//store the new left marker for the new search
							leftpos = x;
						}else{
							right = t;
							rightpos = x;
							if(x == WELL_WIDTH-1)//need to short circuit, otherwise this score wont process. Would need redundant code without the goto
								goto SCORING_HORIZONTAL_SHORT_CIRCUIT;
						}
					}
				}else{//we have a left and a right so a score did happen, we just need to see how far it goes(more of the same color on the right or side of well?)
SCORING_HORIZONTAL_SHORT_CIRCUIT:
					if(icon_x == 255){//first score we found? set the position for the particle chain counter
						icon_x = leftpos+1;
						icon_y = y;
					}
					if((x == WELL_WIDTH-1) || (t != right && t <= BLOCK_BLUE)){//the score has ended, found the edge of the well or a different color marker or empty spot
						
						if(t == right)//must have found the well edge, don't leave this one behind(not trivial to understand why this is needed..)
							rightpos = x;

						leftpos += (y*WELL_WIDTH);
						rightpos += (y*WELL_WIDTH);
						
						while(leftpos <= rightpos){
							p[i].well[leftpos++] |= SCORE;//mark everything from the left to rightmost marker(there could be more than 1 right marker, but we store the last found)
							numscores++;
						}
						left = right = 255;//clear the markers so we can score more than once per line
					}else if(t == right){//we found another right marker. the score is NOT over, there might be another matching marker to the right of this
						rightpos = x;
					}
					//else we found a star or something, which neither means the score is over, nor means it isn't
				}
			}else{//empty
				left = right = 255;
			}
		}
	}


	u8 up,down;
	u8 uppos=0,downpos=0;
	off = WELL_WIDTH;
	//scan vertically
	for(u8 x=0; x<WELL_WIDTH; x++){
		up = down = 255;//clear the markers for a new column
		off = WELL_WIDTH+x;
		for(u8 y=1; y<WELL_HEIGHT; y++){
			t = p[i].well[off]&0x0F;//drop any flags
			off += WELL_WIDTH;
			if(t || down != 255){
				if(up == 255){//we must find a top score marker first
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is a score marker
						up = t;//store it
						uppos = y;
					}
				}else if(down == 255){//once we have a top, we must find a bottom
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is  not a star or anything else, this can make or break the score
						if(t != up){//we found a different color marker, so everything to the top is not a score. start a new scan from here
							up = t;//store the new top marker for the new search
							uppos = y;
						}else{
							down = t;
							downpos = y;
							if(y == WELL_HEIGHT-1)//need to short circuit, otherwise this score wont process. Would need redundant code without the goto
								goto SCORING_VERTICAL_SHORT_CIRCUIT;
						}
					}
				}else{//we have an up and a down so a score did happen, we just need to see how far it goes(more of the same color on the bottom or edge of well?)
SCORING_VERTICAL_SHORT_CIRCUIT:
					if(icon_y == 255){//first score we found? set the position for the particle chain counter
						icon_y = uppos+1;
						icon_x = x;
					}
					if((y == WELL_HEIGHT-1) || (t != down && t <= BLOCK_BLUE)){//the score has ended, found the edge of the well or a different color marker or empty spot
						
						if(t == down)//must have found the well edge, don't leave this one behind(not trivial to understand why this is needed..)
							downpos = y;

						//THIS IS THE BROKEN PART??!?
						uppos *= WELL_WIDTH;//uppos += (y*WELL_WIDTH);
						downpos *= WELL_WIDTH;//downpos += (y*WELL_WIDTH);
						uppos += x;
						downpos += x;
						
						while(uppos <= downpos){
							p[i].well[uppos] |= SCORE;//mark everything from the top to bottom marker(there could be more than 1 bottom marker, but we store the last found)
							numscores++;
							uppos += WELL_WIDTH;
						}
						up = down = 255;//clear the markers so we can score more than once per line
					}else if(t == down){//we found another bottom marker. the score is NOT over, there might be another matching marker below this
						downpos = y;
					}
					//else we found a star or something, which neither means the score is over, nor means it isn't
				}
			}else{//empty
				up = down = 255;
			}
		}
	}
	
	
	u8 pt = PARTICLE_STAR;
	if(numscores){//a score happened, throw a particle
		if(true){//p[i].chain > 1){//do the chain counter icon
			pt = p[i].chain;
			
		}//else first score, draw a flying star instead of the chain counter
		icon_x <<= 1;//convert to tile coords
		icon_y <<= 1;//convert to tile coords
		icon_x += (i?15:2);//add border offset
		icon_x <<= 3;//convert to sprite coords
		icon_y <<= 3;//convert to sprite coords
		AddParticle(icon_x,icon_y,pt,PARTICLE_NORMAL_TIME);
	}
	
	return numscores;
}


static u8 ClearScoredBlocks(u8 i){
	u8 bombs_found = 0;
	u8 vx = (i?15:2);
	u8 vy = 2;
	
	for(u8 j=WELL_WIDTH;j<WELL_SIZE;j++){//first row is invisible
		u8 t = p[i].well[j];
		if(t & SCORE){
			if((t&0x0F) == BLOCK_BOMB)
				bombs_found++;
			
			if((t&0x0F) == BLOCK_GARBAGE){//special case, this turns into a star
				p[i].well[j] = BLOCK_STAR;
				DrawBlock(vx,vy,BLOCK_STAR);//draw the star
			}else{
				p[i].well[j] = 0;
				DrawBlock(vx,vy,0);
			}
		}
		vx += 2;
		if(vx >= (WELL_WIDTH<<1)+(i?15:2)){
			vx = (i?15:2);
			vy += 2;
		}
	}
	return bombs_found;
}

void UartSend_u16(u16 t){
	
}

void UartSend_u8(u8 t){
	
}

#define PACKET_AWAIT_TYPE	0
#define PACKET_AWAIT_IPD	1
#define PACKET_GET_LENGTH	2
#define PACKET_READ_PAYLOAD	3
#define PACKET_ERROR		255
void SendPadUpdate(){/*
	//first send our tick, so that the other side can make sure they did not lose data(probably not on the TCP side, but perhaps UART?)
	NetSend_u16(p[0].tick);//send our current tick. we are always player 0 in our own mind, so are they
	//make sure the other side always knows what our LFSR is, to make synchronizing them easy across games.
	UartSend_u16(p[0].lfsr);//the remote side can detect desyncs, if the lfsr does not match what it expected
	
	UartSend_u8(p[0].padState);//this is compressed to 1 byte because we do not use all the buttons in this game

	if(++net_last_sync_spot == WELL_SIZE)//every tick, we send the other side an authorative state about 1 grid space of our well. Over the course of about a second, any desyncs will be fixed.
		net_last_sync_spot = WELL_WIDTH;
	UartSend_u8(p[0].net_last_sync_spot);
	UartSend_u8(p[0].well[net_last_sync_spot);
*/
}
/*
void SendFullSync(){//something bad happened, and the other side is requesting an exact replica of our state before play can continue
	
}

u8 packet_digits[4];
u8 packet_digits_pos = 0;
void RecvUpdate(){
	//this NEEDS TO BE FAST, and also needs to eat every single byte sent to get it out of the UART buffer. This takes priority over everything else, even game logic, otherwise we WILL have poor network play!!
	while(UartUnreadcount() && packet_parsing_state != PACKET_ERROR){//run through all bytes we have received from the ESP8266 and update the state machine
		
		if(packet_parsing_state == PACKET_AWAIT_TYPE){//we are awaiting the start of a message type from the ESP8266. This is either "+IPD=.." or something we can't handle ie. an error
			if(UartReadChar() == '+')//hopefully this is "+IPD..", we will call it an error if it contains anything else(probably a disconnect)
				packet_parsing_state = PACKET_AWAIT_IPD;
			else
				packet_parsing_state = PACKET_ERROR;
			continue;
		}
		
		if(packet_parsing_state == PACKET_AWAIT_IPD){
			char c = UartReadChar();
			if(c != 'I' && c != 'P' && c != 'D' && c != '=')
				packet_parsing_state = PACKET_ERROR;
			else{
				packet_parsing_state = PACKET_GET_LENGTH;
				packet_digits_pos = 0;
			}
			continue;
		}
		
		if(packet_parsing_state == PACKET_GET_LENGTH){
			char c = UartReadChar();
			if(c == ':'){//next byte is our data
				//figure out what length it is
			}else
				packet_digits[packet_digit_pos++] = c-'0';
			continue;
		}
		
		if(packet_parsing_state == PACKET_READ_PAYLOAD){
			continue;
		}
	}
}
*/
void SynchronizeLFSR(){
	u16 rolling_lfsr = 0b1010101011100010;
	for(u8 i=0;i<MAX_PLAYERS;i++){
		for(u8 j=0;j<32;j++){
			GetPrngNumber(p[i].lfsr);
			p[i].lfsr = GetPrngNumber(0);
			rolling_lfsr += p[i].lfsr;
			if(rolling_lfsr & 0b0000010000000000)
				rolling_lfsr = ((rolling_lfsr&0b1111111100000000)>>8)|((rolling_lfsr&0b0000000011111111)<<8);
			else if(rolling_lfsr & 0b0000000010001000){
				for(u8 k=0;k<(rolling_lfsr&0b11111);k++)
					rolling_lfsr *= (rolling_lfsr+rolling_lfsr);
			}
		}
	}
	for(u8 i=0;i<MAX_PLAYERS;i++)//make sure all players get the same order of blocks throughout the match
		p[i].lfsr = rolling_lfsr;
}


static void AddGarbageLine(u8 i){
	u8 off = WELL_WIDTH;
	GetPrngNumber(p[i].rolling_lfsr);
	
	for(u8 x=0; x<WELL_WIDTH; x++){//move all blocks up one space, and redraw if there is anything there
		off = WELL_WIDTH+x;
		for(u8 y=1;y<WELL_HEIGHT-1;y++){
			if(p[i].well[off+WELL_WIDTH]){
				p[i].well[off] = p[i].well[off+WELL_WIDTH];
				DrawBlockGrid(x,y,i);
			}
			off += WELL_WIDTH;
		}
	}
	
	off = WELL_SIZE-WELL_WIDTH;
	for(u8 x=0; x<WELL_WIDTH; x++){
		
		u8 first_up = 255;
		u8 first_left = 255;
		for(u8 y=WELL_HEIGHT-1; y>0; y--){
			u8 t = p[i].well[(y*WELL_WIDTH)+x];
			if(t >= BLOCK_RED && t <= BLOCK_BLUE){
				first_up = t;
				break;
			}
		}
		
		if(x){
			for(s8 xb=x-1; xb>=0; xb--){//scan left looking for the first score marker
				u8 t = p[i].well[(WELL_SIZE-WELL_WIDTH)+xb];
				if(t >= BLOCK_RED && t <= BLOCK_BLUE){
					first_left = t;
					break;
				}
			}
		}
		
		u8 r;
		do{//find a random block, that will not cause a score in either direction
			r = (GetPrngNumber(0)%sizeof(garbage_pile));
			r = pgm_read_byte(&garbage_pile[r]);
		}while(r == first_up || r == first_left);
		
		p[i].well[off++] = r;
		DrawBlockGrid(x,WELL_HEIGHT-1,i);
	}
}


static u8 ProcessLogic(){
	//First, if a network game is in progress, put out our padstate immediately to minimize latency and maximize UART buffer usage. The tick the input happened needs to be sent first
//	UartSend_u16(p[0].tick);//we are always player 1 and they are always player 2, in our mind. They view us as player 2, and themself as player 1.
//	UartSend_u8(p[0].padState);//this is compressed, since we don't use all the SNES buttons for this game.
	//do not send anymore, until we calculate the outcome of this tick. They will compare the simulation on their side, and compare to our results.

	//GET INPUT STUFF
	for(u8 i=0; i<MAX_PLAYERS; i++){
		if(p[i].state == STATE_DISABLED)
			continue;
//DrawBigChar(0,0,'A'+p[0].state);
LOGIC_TOP:
		if(p[!i].state == STATE_LOST_GAME){
			//p[i].state = STATE_WON_GAME;
			//p[i].state_count = 0;
		}
		
		if(p[i].state == STATE_AWAIT_READY){
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//p[0].oldPadState = 0;p[0].padState=BTN_START;
			if(!p[i].next[0])
				SpawnNewPiece(i);//this also draws the preview
			DrawBigString((i?15:2),3,PSTR("READY]"));
			if(p[!i].state == STATE_COUNT_DOWN){
				p[i].state = STATE_COUNT_DOWN;
				p[i].state_count = p[!i].state_count;
			}
			if((p[i].padState & BTN_START) && !(p[i].oldPadState & BTN_START)){
				p[i].state = STATE_COUNT_DOWN;
				p[i].state_count = (30*4)-1;
			}
if(p[!i].network_state && p[!i].state != STATE_COUNT_DOWN)
	p[i].padState = BTN_START;
else
	p[i].padState = 0;
		}else if(p[i].state == STATE_COUNT_DOWN){
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

			DrawBigString((i?15:2),3,PSTR("READY["));
			if(!p[!i].state || (p[!i].state >= STATE_COUNT_DOWN)){
					
					if(p[i].state_count > 30)
						DrawBigChar((i?20:7),6,'0'+(p[i].state_count/30));
					else
						DrawBigString((i?17:4),6,PSTR("GO[["));
					if(--p[i].state_count == 0){
						p[i].state = STATE_SPAWN_BLOCKS;
						SpawnNewPiece(i);
						DrawRectangle((i?15:2),3,12,5,FIRST_BORDER_TILE);//blank out the round start text
					}
			}
			
		}else if(p[i].state == STATE_LOST_GAME){
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

			if(p[i].state_count < 4){
				p[i].state_count++;
				continue;
			}
			p[i].state_count = 0;
			u8 loff = WELL_WIDTH+2;
			u8 skullplaced = 0;
			for(u8 y=1;y<WELL_HEIGHT;y++){

				if(p[i].well[loff+0] && p[i].well[loff+0] != BLOCK_SKULL){
					p[i].well[loff+0] = BLOCK_SKULL;
					skullplaced = 1;
					for(u8 j=0; j<6; j++){
						if(j == 3 || j == 4)
							continue;
						p[i].well[(loff-2)+j] = 0;
						DrawBlockGrid((loff+j)%WELL_WIDTH,(loff+0)/WELL_WIDTH,i);
					}
					DrawBlockGrid((loff+0)%WELL_WIDTH,(loff+0)/WELL_WIDTH,i);
				}
				if(p[i].well[loff+1] && p[i].well[loff+1] != BLOCK_SKULL){
					p[i].well[loff+1] = BLOCK_SKULL;
					skullplaced = 1;
					DrawBlockGrid((loff+1)%WELL_WIDTH,(loff+1)/WELL_WIDTH,i);
				}
				if(skullplaced){//only do 1 row per tick
					if(loff == WELL_WIDTH+2){//this is the first tick of the losing animation, call the sound effect
						p[i].state_count = 0;
						StopSong();
						AS_TriggerFx(0);
					}
					break;
				}
				loff += WELL_WIDTH;
			}
			if(!skullplaced){//losing animation is done
				DrawBigString((i?18:5),SCREEN_TILES_V-4,PSTR("TRY"));
				DrawBigString((i?16:3),SCREEN_TILES_V-2,PSTR("AGAIN"));
				if(p[i].state_count < 60){//give the losing sound effect some time to finish
					if(++p[i].state_count == 60){//start the song
						//StartSong(MUS_GAME_OVER);
					}
				}
			}
			
		}else if(p[i].state == STATE_WON_GAME){//possible transitions to: STATE_AWAIT_READY
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////			
			if(p[i].state_count < 4){
				p[i].state_count++;
				continue;
			}
			p[i].state_count = 0;
			
			u8 loff = (WELL_SIZE-WELL_WIDTH)-((p[i].state_count/6)*WELL_SIZE);
			for(u8 x=0;x<WELL_WIDTH;x++){//do 1 row per 6 ticks
				p[i].well[loff++] = BLOCK_EMPTY;
				DrawBlockGrid(x,loff/WELL_WIDTH,i);
			}
			DrawBigString((i?15:2),SCREEN_TILES_V-4,PSTR("WINNER"));
			if((p[i].padState & BTN_START) && !(p[i].oldPadState & BTN_START))
				p[i].state = STATE_AWAIT_READY;
			SynchronizeLFSR();//make sure both players get the same block order next game(and take any network issues into consideration?)

		}else{//active playing states, where the in game menu can be brought up
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

			if((p[i].padState & BTN_START) && !(p[i].oldPadState & BTN_START) && !p[i].sub_state){
				p[i].sub_state = SUBSTATE_PAUSE_MENU_BACK;
			}
			if(p[!i].sub_state)//we cannot continue our game logic until the other player leaves their menu
				continue;
			
			if(p[i].sub_state){//we need to process the menu and pause logic
			
				if((p[i].padState & BTN_UP) && !(p[i].oldPadState & BTN_UP)){
					if((--p[i].sub_state) == 0)
						p[i].sub_state = SUBSTATE_PAUSE_MENU_QUIT;
				}else if((p[i].padState & BTN_DOWN) && !(p[i].oldPadState & BTN_DOWN)){
					if((--p[i].sub_state) > SUBSTATE_PAUSE_MENU_QUIT)
						p[i].sub_state = SUBSTATE_PAUSE_MENU_BACK;
				}else if((p[i].padState & BTN_START) && !(p[i].oldPadState & BTN_START)){//the user made a selection
					if(p[i].sub_state == SUBSTATE_PAUSE_MENU_BACK)
						p[i].sub_state = 0;
					else
						return 1;//end logic and return to title screen
				}
				continue;
			}
			
			if(p[i].state == STATE_SPAWN_BLOCKS){//possible transitions to: STATE_LOST_GAME, STATE_MOVING
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
				p[i].piece_count++;
				p[i].garbage_turn = 0;
				if(p[i].well[WELL_WIDTH+2] || p[i].well[WELL_WIDTH+3]){//player loses
					p[i].state = STATE_LOST_GAME;
					p[i].state_count = 0;
					p[!i].state = STATE_WON_GAME;
					p[!i].state_count = 0;
				}else{
					SpawnNewPiece(i);
					p[i].state = STATE_MOVING;
				}
				//goto LOGIC_TOP;//this state does not last a whole tick, but it is easier to break it up into more states instead of inline

			}else if(p[i].state == STATE_SCORING){//possible transitions to: STATE_SCORE_FLASHING, STATE_CHAIN_END, STATE_GARBAGE
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				p[i].state_count = 0;
				if(!ProcessScoring(i)){//no score happened
					if(!p[i].added_chain && p[i].chain >= 2)
						p[i].state = STATE_CHAIN_END;//the end of the player controlled chain, now drop stars until scores stop happening
					else if(p[i].chain >= 2 && p[i].added_chain){
						p[i].state = STATE_ADDED_CHAIN_END;//last star drop didn't score. this state exists only to escape the loop!
						ClearScoredBlocks(i);//eliminate any stars that fell
						u16 send = (u16)(p[i].chain - 1);//lines we’d send
						u16 pending =	(p[!i].garbage_tx > p[i].garbage_rx)
								? (p[!i].garbage_tx - p[i].garbage_rx) : 0;//lines still aimed at us

						u16 cancel = (send < pending) ? send : pending;//lines we cancel
						p[i].garbage_rx += cancel;
						p[i].garbage_tx += (send - cancel);//send any remainder
					}else{//no chain
						p[i].state = STATE_GARBAGE;
						p[i].chain = 0;
						p[i].added_chain = 0;
					}
				}else{//a score did happen
					p[i].chain++;
					p[i].total_stars += p[i].iteration_stars;
					AS_TriggerFx(33);
					p[i].state = STATE_SCORE_FLASHING;
				}
		
			}else if(p[i].state == STATE_SCORE_FLASHING){//possible transitions to: STATE_BOMB, STATE_GRAVITY
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				if(++p[i].state_count < 48){
					if(p[i].state_count&4)
						UndrawScored(i);
					else
						DrawScored(i);
				}else{//done flashing
					/*u8 bombs_cleared = */ClearScoredBlocks(i);//returns >0 if a bomb was cleared
					if(false){//bombs_cleared){
						p[i].state = STATE_BOMB;
						p[i].state_count = 0;
					}else{//no bombs, apply gravity to fill in any newly opened spaces
						if(p[i].added_chain)
							p[i].state = STATE_CHAIN_END;//drop more stars
						else
							p[i].state = STATE_GRAVITY;
						p[i].state_count = 0;
					}
				}
				
			}else if(p[i].state == STATE_GRAVITY){//possible transitions to: STATE_SCORING
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
				
				if(p[i].state_count < 5+3){//slow gravity down a bit
					p[i].state_count++;
					continue;
				}
				if(!ProcessGravity(i)){
					p[i].state = STATE_SCORING;
					p[i].state_count = 0;
				}//else continue processing gravity until nothing falls

			}else if(p[i].state == STATE_MOVING){//possible transitions to: STATE_SET_BLOCKS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				//p[i].blocks[0] |= BLOCK_RED;
				//first blank out the block from last frame, in case it moves due to rotation or falling(avoid repeating code, same cycles in worst case)
				u8 half_step = p[i].blocks[0] & HALFSTEP;//DrawBlock() always takes into account HALFSTEP(which would draw 1 tile lower), stored in the tile value itself(bitwise). Passing 0(to blank) needs special consideration over the actual block value.
				s8 xo = (p[i].x<<1)+(i?15:2);
				s8 yo = (p[i].y<<1);
				DrawBlock(xo,yo,0|half_step);//blank out "planet block", taking HALFSTEP of piece into account
				DrawBlock(xo+pgm_read_byte(&orbital_vpos_lookup[(p[i].r<<1)+0]),yo+pgm_read_byte(&orbital_vpos_lookup[(p[i].r<<1)+1]),0|half_step);//blank out "orbital block"

				s8 planet_grid_off = (p[i].y*WELL_WIDTH)+p[i].x;//grid position of the planet piece
				s8 orbital_grid_off = planet_grid_off+pgm_read_byte(&orbital_grid_lookup[(p[i].r)]);//grid position of the piece that orbits/rotates around

				
				if((p[i].padState & (BTN_LEFT|BTN_RIGHT)) && !(p[i].oldPadState & (BTN_LEFT|BTN_RIGHT))){

						if((p[i].padState & BTN_LEFT)){
							if(p[i].x && !p[i].well[planet_grid_off-1] && !p[i].well[orbital_grid_off-1] && ((p[i].r != 3) || (p[i].x > 1))){//would either block move into something, or the edge?
								if(!(p[i].blocks[0] & HALFSTEP) || (!p[i].well[planet_grid_off+WELL_WIDTH-1] && !p[i].well[orbital_grid_off+WELL_WIDTH-1])){//are we halfway between 2 grid spaces vertically? If so are we overlapping the top of a block?
									p[i].x--;//no, then do it
									planet_grid_off--;
									orbital_grid_off--;
								}
							}
						}else if(p[i].x < WELL_WIDTH-1){//BTN_RIGHT was pushed, would it move into the edge?
							if(!p[i].well[planet_grid_off+1] && !p[i].well[orbital_grid_off+1] && ((p[i].r != 1) || (p[i].x < WELL_WIDTH-2))){//would either block move into something?
								if(!(p[i].blocks[0] & HALFSTEP) || (!p[i].well[planet_grid_off+WELL_WIDTH+1] && !p[i].well[orbital_grid_off+WELL_WIDTH+1])){//are we half way between 2 grid spaces vertically? If so are we overlapping the top of a block?
									p[i].x++;
									planet_grid_off++;
									orbital_grid_off++;
								}
							}
						}
				}
			
				if((p[i].padState & BTN_DOWN) && p[i].state_count > 1)//fall fast
					p[i].state_count = 1;
				else if((p[i].padState & BTN_UP) && !(p[i].oldPadState & BTN_UP)){//instant drop
					p[i].blocks[0] |= HALFSTEP;
					p[i].blocks[1] |= HALFSTEP;
					p[i].blocks[0] ^= HALFSTEP;
					p[i].blocks[1] ^= HALFSTEP;
					s8 planet_grid_off = (p[i].y*WELL_WIDTH)+p[i].x;//grid position of the planet piece
					s8 orbital_grid_off = planet_grid_off+pgm_read_byte(&orbital_grid_lookup[(p[i].r)]);//grid position of the piece that orbits/rotates around
					p[i].well[planet_grid_off] = p[i].blocks[0];
					p[i].well[orbital_grid_off] = p[i].blocks[1];
					p[i].state = STATE_GRAVITY;
					p[i].state_count = 0;
					while(ProcessGravity(i));
					continue;
				}

				u8 rr = 255;
				if((p[i].padState & BTN_Y) && !(p[i].oldPadState & BTN_Y)){//try to rotate left(counterclockwise)
					rr = p[i].r-1;
					if(rr > 3)//roll over
						rr = 3;
				}else if((p[i].padState & BTN_B) && !(p[i].oldPadState & BTN_B)){//try to rotate right(clockwise)
					rr = p[i].r+1;
					if(rr > 3)
						rr = 0;
				}
				
				if(rr != 255){//some rotation was requested, see if it is possible
					//we already know for certain that, in it's unmodified position, both blocks are in free spaces

					s8 pgo = (p[i].y*WELL_WIDTH)+p[i].x;//grid position of the planet piece
					s8 ogo = pgo+pgm_read_byte(&orbital_grid_lookup[rr]);//grid position of the piece that orbits/rotates around
					s8 pgo2;//,ogo2;//position in case of HALFSTEP(where basically the block is overlapping 2 grid spaces vertically)

					if(p[i].blocks[0]&HALFSTEP){
						pgo2 = pgo+WELL_WIDTH;
						//ogo2 = ogo+WELL_WIDTH;
					}else{
						pgo2 = pgo;
						//ogo2 = ogo;
					}

					if(rr == 1 && (p[i].x == WELL_WIDTH-1 || p[i].well[pgo+1] || p[i].well[pgo2+1])){//this rotation would be overlapping the well side, or another block to it's side
						if(!p[i].well[pgo-1] && !p[i].well[ogo-1]){//can do this rotation by moving left?
							pgo--;
							ogo--;
						}else
							rr = 2;
					}
					
					if(rr == 2 && (p[i].y == WELL_HEIGHT-1 || p[i].well[pgo+WELL_WIDTH] || p[i].well[pgo2+WELL_WIDTH])){//this rotation would be overlapping the well bottom, or another block below it
						if(!p[i].well[pgo-WELL_WIDTH] && !p[i].well[ogo+WELL_WIDTH]){//can do this rotation by moving up?
							pgo -= WELL_WIDTH;
							ogo -= WELL_WIDTH;
						}else
							rr = 3;
					
					}
					
					if(rr == 3 && (p[i].x == 0 || p[i].well[pgo-1] || p[i].well[pgo2-1])){//this rotation would be overlapping the side, or another block to the left
						if(!p[i].well[pgo+1] && !p[i].well[ogo+1]){//can do this rotation by moving right?
							pgo++;
							ogo++;
						}else
							rr = 0;//a rotation that should always be possible!
					
					}

					
					if(rr != p[i].r){//we requested a new, and valid rotation. So be it!
						AS_TriggerFx(0);
						p[i].state_count += 2;//add some time...a player can stall the piece indefinitely..if they can keep up a button press rate of 30hz! Their opponent wont mind when they can't!(not good tactics in VS)
						p[i].x = pgo%WELL_WIDTH;//we know both blocks are in bounds
						p[i].y = pgo/WELL_WIDTH;
						p[i].r = rr;
						planet_grid_off = pgo;
						orbital_grid_off = ogo;
					}
				}
				
				
				if(!p[i].state_count){//handle piece dropping
					p[i].state_count = 45;
				
					if(half_step){
						//half_step = 0;
						p[i].blocks[0] ^= HALFSTEP;
						p[i].blocks[1] ^= HALFSTEP;
						p[i].y++;//a half step will always pass, because the check is made before this state that there is a point to move into for each block(planet and orbital)
					}else{
						//we need to make sure there is a place open for the planet and orbital piece before we set the flag. Setting the flag indicates going "half into" a spot, which must be open
						if(((planet_grid_off+WELL_WIDTH) < WELL_SIZE-1) && ((orbital_grid_off+WELL_WIDTH) < WELL_SIZE-1) &&//not going outside of well boundaries?
							!p[i].well[planet_grid_off+WELL_WIDTH] && !p[i].well[orbital_grid_off+WELL_WIDTH]){//an open spot below each block?
						
							//half_step = 1;
							p[i].blocks[0] |= HALFSTEP;
							p[i].blocks[1] |= HALFSTEP;
						}else{//at least one of the blocks is not free to move, don't start the move into the position. We must lock the pieces and let gravity takes it's course
							p[i].state = STATE_SET_BLOCKS;

						}
					}

				
				}else
					p[i].state_count--;

				//draw the blocks in the new position
				xo = (p[i].x<<1)+(i?15:2);//recalculate position in case it changed
				yo = (p[i].y<<1);
				DrawBlock(xo,yo,p[i].blocks[0]);//draw the "planet block"
				DrawBlock(xo+pgm_read_byte(&orbital_vpos_lookup[(p[i].r<<1)+0]),yo+pgm_read_byte(&orbital_vpos_lookup[(p[i].r<<1)+1]),p[i].blocks[1]);//draw the "orbital block"
			
			}else if(p[i].state == STATE_SET_BLOCKS){//possible transitions to: STATE_GRAVITY
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				s8 planet_grid_off = (p[i].y*WELL_WIDTH)+p[i].x;//grid position of the planet piece
				s8 orbital_grid_off = planet_grid_off+pgm_read_byte(&orbital_grid_lookup[(p[i].r)]);//grid position of the piece that orbits/rotates around
				p[i].well[planet_grid_off] = p[i].blocks[0];
				p[i].well[orbital_grid_off] = p[i].blocks[1];
				p[i].state = STATE_GRAVITY;
				p[i].state_count = 0;
				goto LOGIC_TOP;//this state does not last a whole tick, but it is easier to break it up into more states instead of inline...

			}else if(p[i].state == STATE_BOMB){//possible transitions to: STATE_GRAVITY
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				p[i].state = STATE_GRAVITY;
				p[i].state_count = 0;

			}else if(p[i].state == STATE_CHAIN_END){//possible transitions to: STATE_GRAVITY
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				u8 stars = p[i].chain-1;
				stars = pgm_read_byte(&chain_star_count[stars]);//0,2,4,5,6,12,12,12...

				u8 weights[WELL_WIDTH];
				
				for(u8 x=0;x<WELL_WIDTH;x++){//find the height of each column, where lower columns are more desirable
					weights[x] = WELL_HEIGHT;
					
					for(u8 y=1;y<WELL_HEIGHT;y++){
						if(p[i].well[(y*WELL_WIDTH)+x]){
							weights[x] = y;
							break;
						}
					}
				}
				
				for(u8 s=0;s<stars;s++){
					if(stars >= WELL_WIDTH){
						for(u8 x=0;x<WELL_WIDTH;x++)//the top invisible row is only used if more than 6 stars are dropped
							p[i].well[x+0] = BLOCK_STAR|SCORE;
						stars -= WELL_WIDTH;
						continue;
					}

					u8 max = 2;
					u8 mag = 0;
					
					for(u8 x=0;x<WELL_WIDTH;x++){//scan through and find the lowest column available
						if(weights[x] > mag){
							mag = weights[x];
							max = x;
						}
					}
					weights[max] = 0;//don't use this column again
					p[i].well[max+WELL_WIDTH] = BLOCK_STAR|SCORE;
				}

			//	p[i].well[2] = p[i].well[3] = BLOCK_STAR|SCORE;//set SCORE to make sure it goes away at the end
				p[i].added_chain = 1;//we need to keep track of this, to avoid getting stuck in a loop of STATE_CHAIN_END->STATE_GRAVITY->STATE_SCORING->STATE_CHAIN_END->STATE_GRAVITY...
				//seems to always prefer the lowest stacks first
				p[i].state = STATE_GRAVITY;//pull these stars down, then see if they score
				p[i].state_count = 0;
				
			}else if(p[i].state == STATE_ADDED_CHAIN_END){//TODO IS THIS EVEN NECESSARY???!?!
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
				p[i].chain = 0;//break the cycle!
				p[i].state = STATE_GRAVITY;//TODO IS THIS STATE EVEN NECESSARY????!?
				
			}else if(p[i].state == STATE_GARBAGE){//possible transitions: STATE_SPAWN_BLOCKS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////				
				if(p[i].state_count){
					p[i].state_count--;
					continue;
				}
				if((p[i].piece_count & 1) && !p[i].garbage_turn){//baseline auto-rise (no rx increment)
					AddGarbageLine(i);
					p[i].state_count = 15;
					p[i].garbage_turn++;
				}else if(p[i].garbage_rx < p[!i].garbage_tx){//garbage from enemy
					AddGarbageLine(i);
					p[i].state_count = 15;
					p[i].garbage_rx++;//track it
					if(++p[i].garbage_turn == MAX_TURN_GARBAGE)
						p[i].state = STATE_SPAWN_BLOCKS;
				}else if(p[i].padState & BTN_A){//manual rise
					AddGarbageLine(i);
					p[i].state_count = 30;
				}else{
					p[i].state = STATE_SPAWN_BLOCKS;
				}	
			}//else if(p[i].state == ...
		}//active playing states, where the in game menu can be brought up
	}//for(u8 i=0;i<MAX_PLAYERS;i++)

	////every tick, we send the other side an authorative state about 1 grid space of our well. Over time(about 1 second), this should allow us to fix desyncs automatically
//	if(++p[0].net_last_sync_spot == WELL_SIZE)
//		p[0].net_last_sync_spot = WELL_WIDTH;
//	UartSend_u8(p[0].net_last_sync_spot);
//	UartSend_u8(p[0].well[p[0].net_last_sync_spot]);
	
	return 0;
}

	
void ResetGame(){
	for(u8 i=0;i<MAX_PLAYERS;i++){
		u8 *t = (u8 *)&p[i];
		for(u8 j=0;j<sizeof(player_t);j++)
			*t = 0;
		
		p[i].x = 2;
	}
}


void AnimateStars(){
//return;
	static u8 offset = 0;
	u8 start = offset;

	for(u8 i=0; i<MAX_PLAYERS; i++){
		if(p[i].state == STATE_LOST_GAME || p[i].state == STATE_WON_GAME)//TODO just remove start from fields?
			continue;
		u8 vxoff = (i?15:2);
		offset = start;
		for(u8 k=0;k<WELL_WIDTH/1;k++){
			u8 t = p[i].well[offset];
			if(!(t & SCORE) && (t & 0x0F) >= BLOCK_STAR && (t & 0x0F) < BLOCK_SKULL){
				if((++t & 0x0F) == BLOCK_SKULL)//roll over
					t = (BLOCK_STAR|(t & HALFSTEP));
				p[i].well[offset] = t;
				DrawBlock(vxoff+((offset%WELL_WIDTH)<<1),0+((offset/WELL_WIDTH)<<1),t);
			}
			offset++;
		}
	}

	if(offset >= WELL_WIDTH*WELL_HEIGHT)
		offset = 0;
}

/*
void DrawBigSpriteChar(u8 x, u8 y, u8 c){
	u16 moff = c*4;
	SetSprite(x+0,y+0,pgm_read_byte(&big_font_maps[moff++]),0);
	SetSprite(x+8,y+0,pgm_read_byte(&big_font_maps[moff++]),0);
	SetSprite(x+0,y+8,pgm_read_byte(&big_font_maps[moff++]),0);
	SetSprite(x+8,y+8,pgm_read_byte(&big_font_maps[moff++]),0);

}


void DrawSpriteString(u8 x, u8 y, const char *str){
	int i=0;
	char c;

	while(1){
		c=pgm_read_byte(str++);//&(str[i++]));		
		if(c!=0){
			if(c == ' '){
				x += 16;
				continue;
			}
			//c&= 127;//c=((c&127)-32);			
			if(c >= '0' && c <= '9')
				c -= '0';
			else if(c >= 'A' && c <= '^')
				c -= '7';

			DrawBigSpriteChar(x,y,c);
			x += 16;
		}else{
			break;
		}
	}
}


void DrawRamTileMap(u8 x, u8 y, const char *map){
	u8 mapWidth=pgm_read_byte(&(map[0]));
	u8 mapHeight=pgm_read_byte(&(map[1]));
		
	for(u8 dy=0;dy<mapHeight;dy++)
		for(u8 dx=0;dx<mapWidth;dx++)
			vram[((y+dy)*VRAM_TILES_H)+(x+dx)] = pgm_read_byte(&map[(dy*mapWidth)+dx+2]);					

}
*/
void DrawBigChar(u8 x, u8 y, u8 c){
	if(c >= '0' && c <= '9')
		c -= '0';
	else if(c >= 'A' && c <= '^')
		c -= '7';
	u16 moff = c*4;
	u16 voff = (y*VRAM_TILES_H)+x;
	
	vram[voff++]	= pgm_read_byte(&big_font_maps[moff++]);
	vram[voff]		= pgm_read_byte(&big_font_maps[moff++]);
	
	voff += VRAM_TILES_H-1;
	vram[voff++]	= pgm_read_byte(&big_font_maps[moff++]);
	vram[voff]		= pgm_read_byte(&big_font_maps[moff]);

}

void DrawBigString(u8 x, u8 y, const char *str){
	while(1){
		char c=pgm_read_byte(str++);//&(str[i++]));		
		if(c!=0){
			if(c == ' '){
				x += 2;
				continue;
			}
			//c&= 127;//c=((c&127)-32);			

			DrawBigChar(x,y,c);
			x += 2;
		}else{
			break;
		}
	}
}

void DrawWell(u8 i){
	u8 woff = WELL_WIDTH;//first row is invisible
	for(u8 y=0+2; y<2+24; y+=2){
		for(u8 x=0+2; x<2+12; x+=2){
			u8 t = p[i].well[woff++];
			DrawBlock(x,y,t);
		}
	}
}


void DrawScored(u8 i){
	u8 woff = WELL_WIDTH;//first row is invisible
	u8 voff = (i?13:0);
	
	for(u8 y=0+2; y<2+24; y+=2){
		for(u8 x=0+2; x<2+12; x+=2){
			u8 t = p[i].well[woff++];
			if(t & SCORE){
				t = 0|(t&HALFSTEP);
				DrawBlock(x+voff,y,t);
			}
		}
	}
}


void UndrawScored(u8 i){
	u8 woff = WELL_WIDTH;//first row is invisible
	u8 voff = (i?13:0);
	
	for(u8 y=0+2; y<2+24; y+=2){
		for(u8 x=0+2; x<2+12; x+=2){
			u8 t = p[i].well[woff++];
			if(!(t & SCORE)){
				continue;
			}
			DrawBlock(x+voff,y,t);
		}
	}
}


void DrawPreview(u8 i){
	u16 voff = (1*VRAM_TILES_H)+(i?19:6);
	u8 toff = ((p[i].next[0]-1)<<2)+RAM_TILES_COUNT+2;

	vram[voff++] = toff++;
	vram[voff++] = toff;
	
	toff = ((p[i].next[1]-1)<<2)+RAM_TILES_COUNT+2;

	vram[voff++] = toff++;
	vram[voff] = toff;
}


void DrawScreen(){
	FillScreenPattern();
	DrawFrame(5,0,6,2);	
	DrawFrame(1,1,14,26);

	DrawFrame(18,0,6,2);
	DrawFrame(14,1,14,26);

	for(u8 i=6; i<6+4; i++){
		SetTile(i+0,1,FIRST_BORDER_TILE);
		SetTile(i+13,1,FIRST_BORDER_TILE);
	}

	SetTile(14,1,FIRST_BORDER_TILE+7);
	//SetTile(14,SCREEN_TILES_V-1,FIRST_BORDER_TILE+7);
	SetTile(5,1,FIRST_BORDER_TILE+4);
	SetTile(10,1,FIRST_BORDER_TILE+3);
	SetTile(18,1,FIRST_BORDER_TILE+4);
	SetTile(23,1,FIRST_BORDER_TILE+3);
	
	for(u8 i=0; i<MAX_PLAYERS; i++){
		DrawPreview(i);
		DrawWell(i);
	}
	

}


int main(){
	
	SetUserPostVsyncCallback(&VsyncHook);
	InitMusicPlayer(patches);
	GetPrngNumber(GetTrueRandomSeed());
	SetSpritesTileBank(0,sprite_tiles);
	SetTileTable(rom_tiles);
	
//	Intro();
/*
for(u16 i=0; i<VRAM_SIZE; i++){
	vram[i] = i;
}
while(1);
*/
	SetMasterVolume(0);//AS_MASTER_VOLUME);
	
TITLE_TOP:
	TitleScreen();
	
	ai[0].pawn = 0;
	ai[0].state = AI_WAIT_ROUND_START;
	ai[1].pawn = 1;
	ai[1].state = AI_WAIT_ROUND_START;
	p[0].network_state = 1;
	p[1].network_state = 1;

	p[0].state = STATE_AWAIT_READY;
	p[1].state = STATE_AWAIT_READY;
	p[0].next[0] = 0;
	p[1].next[0] = 0;

//p[0].lfsr = p[1].lfsr = 0xACE;
	ResetGame();
	DrawScreen();
	FadeIn(1,false);

	while(1){
	//	ResetSprites();
		if(ProcessLogic())
			goto TITLE_TOP;
		ProcessAI();
		AnimateStars();
		ProcessParticles();
		global_frame++;
		WaitVsync(1);
	}
}



static u8 AIApplyAndSettle(u8 i, u8 useNext, u8 column, u8 rotation){
	// Validate horizontal rotations against walls
	if((rotation==1 && column >= (WELL_WIDTH-1)) || (rotation==3 && column==0))
		return 0;

	const u8 pawn = ai[i].pawn;

	// Spawn anchor (planet) at row 3, requested column
	u16 base = (3u*WELL_WIDTH) + column;

	// Orbital offset from lookup table (PROGMEM -> signed)
	s8 d = (s8)pgm_read_byte(&orbital_grid_lookup[rotation]);
	s16 orb = (s16)base + d;

	// Guard against horizontal wrap (left/right rotations must stay on the row)
	if(rotation==1 && (orb % WELL_WIDTH) < (base % WELL_WIDTH)) return 0;
	if(rotation==3 && (orb % WELL_WIDTH) > (base % WELL_WIDTH)) return 0;

	// Choose which piece to place (mask flags just in case)
	u8 A = (useNext ? p[pawn].next[0]   : p[pawn].blocks[0]) & 0x0F;
	u8 B = (useNext ? p[pawn].next[1]   : p[pawn].blocks[1]) & 0x0F;

	// Spawn overlap check (if spawn cells are occupied, treat as illegal)
	if(ai[i].well[base] || ai[i].well[orb]) return 0;

	// Place into the scratch well
	ai[i].well[base] = A;
	ai[i].well[orb]  = B;

	// Gravity until stable (no scoring here)
	u8 fell;
	do{
		fell = 0;
		for(u16 idx=WELL_WIDTH; idx < (WELL_SIZE - WELL_WIDTH); idx++){
			if(ai[i].well[idx] && !ai[i].well[idx + WELL_WIDTH]){
				ai[i].well[idx + WELL_WIDTH] = ai[i].well[idx];
				ai[i].well[idx] = 0;
				fell = 1;
			}
		}
	}while(fell);

	return 1;
}

static inline u8 AIDangerCheck(u8 pawn){
    u8 d = 0;
    const u8 *w = p[pawn].well;
    for(u8 y = 1; y <= AI_DANGER_ROWS; y++){
        u8 base = y * WELL_WIDTH;
        for(u8 x = 0; x < WELL_WIDTH; x++)
            d += !!w[base + x];//occupied?
    }
    return d;
}

typedef struct { s16 val; u8 idx; } AiTop;

static inline u8 ai_pick_top4(const s16 *score, u8 count, u8 out_idx[4]){
    const AiTop init = (AiTop){ AI_NEG_INF, 0xFF };
    AiTop t0 = init, t1 = init, t2 = init, t3 = init;

    for(u8 j=0; j<count; j++){
        s16 s = score[j];
        if (s > t0.val || (s == t0.val && j < t0.idx)) { t3 = t2; t2 = t1; t1 = t0; t0 = (AiTop){s,j}; }
        else if (s > t1.val || (s == t1.val && j < t1.idx)) { t3 = t2; t2 = t1; t1 = (AiTop){s,j}; }
        else if (s > t2.val || (s == t2.val && j < t2.idx)) { t3 = t2;              t2 = (AiTop){s,j}; }
        else if (s > t3.val || (s == t3.val && j < t3.idx)) {                        t3 = (AiTop){s,j}; }
    }

    out_idx[0] = t0.idx; out_idx[1] = t1.idx; out_idx[2] = t2.idx; out_idx[3] = t3.idx;

    u8 n = 0;
    if (t0.idx != 0xFF) n++;
    if (t1.idx != 0xFF) n++;
    if (t2.idx != 0xFF) n++;
    if (t3.idx != 0xFF) n++;
    return n;
}


static void AINextMove(u8 i){
	ai[i].state = AI_CALCULATE_MOVE;
	ai[i].stuck_count = 0;
	ai[i].iteration = 0;
	ai[i].iteration2 = 0;
	ai[i].iteration3 = 0;
	ai[i].padState &= ~BTN_DOWN;
	ai[i].best_n = 0;

	for(u8 j=0; j<WELL_WIDTH*4; j++)
		ai[i].score[j] = AI_NEG_INF;
}


static void ProcessAI(){
    u8 ai_ticks = AI_TICKS_PER_FRAME;
    static u8 rr = 0;
    u8 start = rr++ % MAX_AIS;

    for(u8 turn=0; turn<MAX_AIS; turn++){
        u8 i = (start+turn)%MAX_AIS;
ai[i].difficulty = AI_MAX_DIFFICULTY;
        if(!ai[i].state) continue;

        const u8 pawn = ai[i].pawn;
        if(p[pawn].state == STATE_LOST_GAME || p[pawn].state == STATE_WON_GAME) continue;

        if(p[pawn].state == STATE_SPAWN_BLOCKS){
            AINextMove(i);
        }

        // ---------- 1) First-ply search ----------
        if(ai[i].state & AI_CALCULATE_MOVE){
            if(!ai_ticks) continue;
            ai_ticks--;

            if(ai[i].iteration < WELL_WIDTH*4){
                u8 col = ai[i].iteration >> 2;
                // skip columns that are unreachable (row 1 & 2 must be clear)
                if(!p[pawn].well[WELL_WIDTH+col] && !p[pawn].well[(WELL_WIDTH*2)+col]){
                    ai[i].score[ai[i].iteration] = AISimulateMove(i,ai[i].iteration,0);
                }else{
                    ai[i].score[ai[i].iteration] = AI_NEG_INF;
                }
                ai[i].iteration++;
            }else{
                ai[i].iteration2 = 0;
                ai[i].iteration3 = 0;

                u8 top4[4];
                u8 n = ai_pick_top4(ai[i].score, WELL_WIDTH*4, top4);
                ai[i].best_n = n;
                for(u8 k=0;k<n;k++) ai[i].best[k] = top4[k];

                if(n == 0){
                    // nothing legal/viable, just drop where we are
                    ai[i].target_x        = p[pawn].x;
                    ai[i].target_rotation = p[pawn].r;
                    ai[i].state           = AI_IMPLEMENT_MOVE;
                }else{
                    ai[i].state = AI_REFINE_MOVE;
                }
            }
        }

        // ---------- 2) Two-ply refine on top-N ----------
        if(ai[i].state & AI_REFINE_MOVE){
            if(!ai_ticks) continue;

            u8 refine_limit = (AIDangerCheck(ai[i].pawn) >= AI_DANGER_THR) ? 1 : AI_SECONDARY_MOVES;
            if(refine_limit > ai[i].best_n) refine_limit = ai[i].best_n;

            while(ai_ticks && ai[i].iteration2 < refine_limit){
                u8 m1 = ai[i].best[ai[i].iteration2];
                u8 m2 = ai[i].iteration3;

                if(ai[i].iteration3 == 0) ai[i].score[m1] = AI_NEG_INF;

                s16 s = AIScoreTwoPly(i, m1, m2);
                if(s > ai[i].score[m1]) ai[i].score[m1] = s;

                ai[i].iteration3++;
                if(ai[i].iteration3 >= (WELL_WIDTH*4)){
                    ai[i].iteration3 = 0;
                    ai[i].iteration2++;
                }
                ai_ticks--;
            }

            // done with the batch?
            u8 done_limit = (AIDangerCheck(ai[i].pawn) >= AI_DANGER_THR) ? 1 : AI_SECONDARY_MOVES;
            if(done_limit > ai[i].best_n) done_limit = ai[i].best_n;

            if(done_limit == 0){
                ai[i].target_x        = p[pawn].x;
                ai[i].target_rotation = p[pawn].r;
                ai[i].state           = AI_IMPLEMENT_MOVE;
            }else if(ai[i].iteration2 >= done_limit){
                s16 best = AI_NEG_INF; 
                u8  sel  = ai[i].best[0];
                for(u8 j=0;j<done_limit;j++){
                    u8 idx = ai[i].best[j];
                    s16 s  = ai[i].score[idx];
                    if(s >= best){ best = s; sel = idx; }
                }
                ai[i].target_x        = sel / 4;
                ai[i].target_rotation = sel % 4;
                ai[i].state           = AI_IMPLEMENT_MOVE;
            }
        }

        // ---------- 3) Implement target (rotate/translate/drop) ----------
if(ai[i].state & AI_IMPLEMENT_MOVE){
    ai[i].padState = 0;

    if(ai[i].wait){
        ai[i].wait--;
    }else{
        const u8 step_delay = pgm_read_byte(&AI_STEP_DELAY[ai[i].difficulty]);
        u8 acted = 0;

        // 1) MOVE first
        if(p[pawn].x != ai[i].target_x && !acted){
            const s8 dx = (ai[i].target_x < p[pawn].x) ? -1 : +1;

            // positions now
            s16 pgo = (s16)p[pawn].y * WELL_WIDTH + p[pawn].x;
            s16 ogo = pgo + (s8)pgm_read_byte(&orbital_grid_lookup[p[pawn].r]);
            const u8 half = !!((p[pawn].blocks[0] | p[pawn].blocks[1]) & HALFSTEP);

            // neighbours at current row (top half)
            s16 p_top = pgo + dx;
            s16 o_top = ogo + dx;

            u8 ok = 1;
            if (p_top < 0 || o_top < 0 ||
                p_top >= (s16)WELL_SIZE || o_top >= (s16)WELL_SIZE ||
                (p_top/WELL_WIDTH)!=(pgo/WELL_WIDTH) ||
                (o_top/WELL_WIDTH)!=(ogo/WELL_WIDTH) ||
                p[pawn].well[p_top] || p[pawn].well[o_top]) {
                ok = 0;
            } else if (half) {
                s16 p_bot = p_top + WELL_WIDTH;
                s16 o_bot = o_top + WELL_WIDTH;
                if (p_bot >= (s16)WELL_SIZE || o_bot >= (s16)WELL_SIZE ||
                    p[pawn].well[p_bot] || p[pawn].well[o_bot]) ok = 0;
            }

            if(ok){
                ai[i].padState |= (dx < 0 ? BTN_LEFT : BTN_RIGHT);
                ai[i].wait = step_delay;
                acted = 1;
            }else{
                // blacklist this target & pick next best; if none, drop here
                const u8 cur = (ai[i].target_x*4)+ai[i].target_rotation;
                ai[i].score[cur] = AI_NEG_INF;

                s16 best = AI_NEG_INF; u8 sel = 0xFF;
                for(u8 j=0;j<AI_SECONDARY_MOVES;j++){
                    u8 idx = ai[i].best[j];
                    s16 s  = ai[i].score[idx];
                    if(s > best){ best = s; sel = idx; }
                }
                if(sel != 0xFF){
                    ai[i].target_x        = sel/4;
                    ai[i].target_rotation = sel%4;
                    ai[i].wait = step_delay; // small pause before trying new plan
                    acted = 1;
                }else{
                    ai[i].state    = AI_WAIT_NEXT_MOVE; // no path: just drop
                    ai[i].padState = 0;
                    acted = 1;
                }
            }
        }

        // 2) ROTATE next
        if(!acted && p[pawn].r != ai[i].target_rotation){
            if(ai[i].target_rotation == 0 && p[pawn].r == 3)
                ai[i].padState |= BTN_SR;
            else if(ai[i].target_rotation < p[pawn].r)
                ai[i].padState |= BTN_Y;
            else
                ai[i].padState |= BTN_B;

            ai[i].wait = step_delay;
            acted = 1;
        }

        // 3) Aligned: ask to drop on next state
        if(!acted && p[pawn].x == ai[i].target_x && p[pawn].r == ai[i].target_rotation){
            ai[i].state = AI_WAIT_NEXT_MOVE; // your existing BTN_UP logic will fire
            ai[i].wait  = step_delay;
        }
    }
}
        // ---------- 4) Wait states ----------
        if(ai[i].state & AI_WAIT_NEXT_MOVE){
            if(ai[i].padState) ai[i].padState = 0;
            else               ai[i].padState = BTN_UP; // instant drop
        }else if(ai[i].state & AI_WAIT){
            if(ai[i].wait == 0) ai[i].state ^= AI_WAIT;
            else                ai[i].wait--;
        }else if(ai[i].state & AI_WAIT_ROUND_START){
            if(!(p[pawn].state == STATE_AWAIT_READY || p[pawn].state == STATE_COUNT_DOWN))
                AINextMove(i);
        }
    }
}

static void AIBufferWell(u8 i){
	const u8 pawn = ai[i].pawn;
	for(u8 j=0;j<WELL_SIZE;j++)
		ai[i].well[j] = p[pawn].well[j] & 0x0F; // drop SCORE/HALFSTEP/etc
}

void AISimulateGravity(u8 i){
	u8 off;
	
	for(u8 x=0;x<WELL_WIDTH;x++){
		off = x+WELL_WIDTH;
		
		for(u8 y=1;y<WELL_HEIGHT-1;y++){//move all blocks down until they land on something
			if(ai[i].well[off]){
				if(!ai[i].well[off+WELL_WIDTH]){
					ai[i].well[off+WELL_WIDTH] = ai[i].well[off];
					ai[i].well[off] = 0;
				}
			}
			off += WELL_WIDTH;
		}
	}
}

void AIDrawWell(u8 i);

s16 AISimulateScoring(u8 i){
	

	u8 numscores = 0;
	u8 chain = 0;
	u8 didstars = 0;
	u8 firstpass = 0;

AI_SCORING_TOP:
	if(!firstpass){
		firstpass = 1;
		goto AI_SCORING_GRAVITY;//pull the blocks we just placed, down
	}
	u8 off = WELL_WIDTH;//first row is not visible
	u8 left,right,t;
	u8 leftpos=0,rightpos=0;
	u8 iterationscores = 0;

	//scan horizontally
	for(u8 y=1;y<WELL_HEIGHT;y++){
		left = right = 255;//clear the markers for a new row
		for(u8 x=0;x<WELL_WIDTH;x++){
			t = ai[i].well[off++]&0x0F;//drop flags from a previous step(IS THIS NECESSARY, SHOULDN'T EACH WELL FILLL DO THIS ALREADY?)
			if(t || right != 255){
				if(left == 255){//we must find a left score marker first
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is a score marker
						left = t;//store it
						leftpos = x;
					}
				}else if(right == 255){//once we have a left, we must find a right
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is  not a star or anything else, this can make or break the score
						if(t != left){//we found a different color marker, so everything to the left is not a score. start a new scan from here
							left = t;//store the new left marker for the new search
							leftpos = x;
						}else{
							right = t;
							rightpos = x;
							if(x == WELL_WIDTH-1)//need to short circuit, otherwise this score wont process. Would need redundant code without the goto
								goto AI_SCORING_HORIZONTAL_SHORT_CIRCUIT;
						}
					}
				}else{//we have a left and a right so a score did happen, we just need to see how far it goes(more of the same color on the right or side of well?)
AI_SCORING_HORIZONTAL_SHORT_CIRCUIT:

					if((x == WELL_WIDTH-1) || (t != right && t <= BLOCK_BLUE)){//the score has ended, found the edge of the well or a different color marker or empty spot
						
						if(t == right)//must have found the well edge, don't leave this one behind(not trivial to understand why this is needed..)
							rightpos = x;

						leftpos += (y*WELL_WIDTH);
						rightpos += (y*WELL_WIDTH);
						
						while(leftpos <= rightpos){
							ai[i].well[leftpos++] |= SCORE;//mark everything from the left to rightmost marker(there could be more than 1 right marker, but we store the last found)
						}
						left = right = 255;//clear the markers so we can score more than once per line
					}else if(t == right){//we found another right marker. the score is NOT over, there might be another matching marker to the right of this
						rightpos = x;
					}
					//else we found a star or something, which neither means the score is over, nor means it isn't
				}
			}else{//empty
				left = right = 255;
			}
		}
	}


	u8 up,down;
	u8 uppos=0,downpos=0;
	u8 fell = 0;
	//scan vertically
	for(u8 x=0;x<WELL_WIDTH;x++){
		up = down = 255;//clear the markers for a new column
		off = WELL_WIDTH+x;
		for(u8 y=1;y<WELL_HEIGHT;y++){
			t = ai[i].well[off]&0x0F;//flags are dropped during copy???
			off += WELL_WIDTH;
			if(t || down != 255){
				if(up == 255){//we must find a top score marker first
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is a score marker
						up = t;//store it
						uppos = y;
					}
				}else if(down == 255){//once we have a top, we must find a bottom
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is  not a star or anything else, this can make or break the score
						if(t != up){//we found a different color marker, so everything to the top is not a score. start a new scan from here
							up = t;//store the new top marker for the new search
							uppos = y;
						}else{
							down = t;
							downpos = y;
							if(y == WELL_HEIGHT-1)//need to short circuit, otherwise this score wont process. Would need redundant code without the goto
								goto AI_SCORING_VERTICAL_SHORT_CIRCUIT;
						}
					}
				}else{//we have an up and a down so a score did happen, we just need to see how far it goes(more of the same color on the bottom or edge of well?)
AI_SCORING_VERTICAL_SHORT_CIRCUIT:

					if((y == WELL_HEIGHT-1) || (t != down && t <= BLOCK_BLUE)){//the score has ended, found the edge of the well or a different color marker or empty spot
						
						if(t == down)//must have found the well edge, don't leave this one behind(not trivial to understand why this is needed..)
							downpos = y;

						uppos *= WELL_WIDTH;//uppos += (y*WELL_WIDTH);
						downpos *= WELL_WIDTH;//downpos += (y*WELL_WIDTH);
						uppos += x;
						downpos += x;
						
						while(uppos <= downpos){
							ai[i].well[uppos] |= SCORE;//mark everything from the top to bottom marker(there could be more than 1 bottom marker, but we store the last found)
							uppos += WELL_WIDTH;
						}
						up = down = 255;//clear the markers so we can score more than once per line
					}else if(t == down){//we found another bottom marker. the score is NOT over, there might be another matching marker below this
						downpos = y;
					}
					//else we found a star or something, which neither means the score is over, nor means it isn't
				}
			}else{//empty
				up = down = 255;
			}
		}
	}
	
	

	off = WELL_WIDTH;
	while(off < WELL_SIZE){//clear out scored blocks
		if(ai[i].well[off] & SCORE){
			if(false){//ai[i].well[s] == BLOCK_BOMB){
				
			}else{
				ai[i].well[off] = 0;

				iterationscores++;
			}
		}
		off++;
	}
//	AIDrawWell(i);
	if(!iterationscores){//no score this time through
		if(chain > 1){//could stars drop?
			if(didstars)//already dropped stars, and there was no score.
				return numscores;
			else{//need to drop stars and see if they score
				didstars = 1;

			}
		}else//no score, no stars, done.
			return numscores;
	}else{
		chain++;
		numscores += (u16)iterationscores * (u16)chain;
	}
	
AI_SCORING_GRAVITY:

	do{
		fell = 0;
		off = WELL_WIDTH;
		while(off < (WELL_SIZE-WELL_WIDTH)){//simulate gravity
			if(ai[i].well[off] && !ai[i].well[off+WELL_WIDTH]){
				ai[i].well[off+WELL_WIDTH] = ai[i].well[off];
				ai[i].well[off] = 0;
				fell = 1;
			}
			off++;
		}
//AIDrawWell(i);
	}while(fell);
	
	goto AI_SCORING_TOP;//go back through it all until a score fails to happen
}

void AIDrawWell(u8 i){
return;
//if(!(p[0].padState & BTN_B))
//return;

	u8 woff = WELL_WIDTH;//first row is invisible
	for(u8 y=0+2;y<2+24;y+=2){
		for(u8 x=0+2;x<2+12;x+=2){
			u8 t = ai[i].well[woff++]&0x0F;
			DrawBlock(x,y,t);
		}
	}

	WaitVsync(60);
}

static void AIDrawScores(u8 i){

	DrawBigChar(0,4,'0'+ai[i].target_x);
	DrawBigChar(0,6,'0'+ai[i].target_rotation);
return;
	for(u8 j=0;j<WELL_WIDTH;j++){
		for(u8 k=0;k<4;k++){
			DrawBigChar(2+(j*2),1+(k*2),'0'+ai[i].score[(j*4)+k]);
		}
	}
}

static inline s16 clamp_s16(int32_t x){
	if(x < AI_NEG_INF)
		return AI_NEG_INF;
	if(x > AI_MAX_SCORE)
		return AI_MAX_SCORE;
	return (s16)x;
}

static s16 AISimulateMove(u8 i, u8 m, u8 n) {
	u8 rotation = m & 3;		  // 0..3
	u8 column   = m >> 2;		 // 0..WELL_WIDTH-1

	// impossible along walls: horizontal left at col 0, horizontal right at last col
	if((column == 0 && rotation == 3) || (column == (WELL_WIDTH - 1) && rotation == 1))
		return (int16_t)0;

	AIBufferWell(i);			  // copy live board into ai[i].well
	u8 pawn = ai[i].pawn;

	// remove the live falling piece from scratch well so it doesn't collide with our sim
	int16_t planet_grid_off  = (int16_t)p[pawn].y * WELL_WIDTH + p[pawn].x;
	int16_t orbital_grid_off = planet_grid_off + (int8_t)pgm_read_byte(&orbital_grid_lookup[p[pawn].r]);
	ai[i].well[planet_grid_off]  = 0;
	ai[i].well[orbital_grid_off] = 0;

	// hypothetical spawn at row 3, desired (column,rotation)
	planet_grid_off  = 3 * WELL_WIDTH + column;
	orbital_grid_off = planet_grid_off + (int8_t)pgm_read_byte(&orbital_grid_lookup[rotation]);

	// legality: the two spawn cells and the cells below them must be free in the *scratch* well
	if (ai[i].well[planet_grid_off] || ai[i].well[orbital_grid_off])			 return 0;
	////////if (ai[i].well[planet_grid_off + WELL_WIDTH] || ai[i].well[orbital_grid_off + WELL_WIDTH]) return 0;

	// place current or next piece
	ai[i].well[planet_grid_off]  = n ? p[pawn].next[0]   : p[pawn].blocks[0];
	ai[i].well[orbital_grid_off] = n ? p[pawn].next[1]   : p[pawn].blocks[1];

	// settle & score (this mutates ai[i].well)
	int16_t score = AISimulateScoring(i);

	const u8 danger = AIDangerCheck(ai[i].pawn);
	if(danger >= AI_DANGER_THR){
		if(score > 0)
			score += AI_DANGER_BONUS;
		else
			score -= AI_DANGER_PENALTY;
	}

	return score;
}

static s16 AIScoreTwoPly(u8 i, u8 m1, u8 m2){
	// m1/m2 are 0..(WELL_WIDTH*4-1) => (col,rot)
	u8 col1 = m1/4, rot1 = m1%4;
	u8 col2 = m2/4, rot2 = m2%4;

	// start from live board
	AIBufferWell(i);

	// place current piece at (col1,rot1), settle & score
	if(!AIApplyAndSettle(i, 0, col1, rot1)) return INT16_MIN/2;
	s16 score = AISimulateScoring(i);

	const u8 danger = AIDangerCheck(ai[i].pawn);
	if(danger >= AI_DANGER_THR){
		if(score > 0)
			score += AI_DANGER_BONUS;
		else
			score -= AI_DANGER_PENALTY;
	}

	// place next piece at (col2,rot2), settle & score
	if(!AIApplyAndSettle(i, 1, col2, rot2)) return INT16_MIN/2;
	score += AISimulateScoring(i);

	return score;
}