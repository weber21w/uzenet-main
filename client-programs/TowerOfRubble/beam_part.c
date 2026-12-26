
u8 FindGroundColumn(void){
	u8 attempts = 32;
	u16 base = (u16)(SCREEN_TILES_V-2)*(u16)VRAM_TILES_H;

	// 1) Try random columns a few times
	while(attempts--){
		u8 x = 1 + (GetPrngNumber(0) % (SCREEN_TILES_H-2));
		u8 t = vram[base + x];
		if(t >= RAM_TILES_COUNT+FIRST_GROUND_TILE &&
		   t <= RAM_TILES_COUNT+LAST_GROUND_TILE)
			return x;
	}

	// 2) Fallback: scan from left or right
	if(GetPrngNumber(0) & 1){
		// left -> right
		for(u8 x=1; x<SCREEN_TILES_H-1; x++){
			u8 t = vram[base + x];
			if(t >= RAM_TILES_COUNT+FIRST_GROUND_TILE &&
			   t <= RAM_TILES_COUNT+LAST_GROUND_TILE)
				return x;
		}
	}else{
		// right -> left
		for(s8 x=(s8)(SCREEN_TILES_H-2); x>=1; x--){
			u8 t = vram[base + (u8)x];
			if(t >= RAM_TILES_COUNT+FIRST_GROUND_TILE &&
			   t <= RAM_TILES_COUNT+LAST_GROUND_TILE)
				return (u8)x;
		}
	}

	// No ground at all
	return 255;
}

void UpdateMap(){
	AnimateStars();
	AnimateLava();

	if(++global_frame > 60000UL)
		global_frame = 0;

	if(game_state & GS_TITLE_SCREEN)
		return;

	////////////////////////////////////////////////////////////////////////////////////////
	////////Vertical Beam(every 1s), single block drop to raise islands
	////////can fall on dissolving but not on water(double vertical and horizontal drop do)
	////////////////////////////////////////////////////////////////////////////////////////
	if(!beam_v_next){//place block at last position and test hit against player; otherwise setup the new target x/y position
		beam_v_next = (64*1);

		if(beam_v_x != 255){
			u16 voff = beam_v_x;
			for(u8 y=0; y<SCREEN_TILES_V-1; y++){//clean up old beam
				u8 t = vram[voff];
				if(t >= (RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE) && t <= (RAM_TILES_COUNT+LAST_BEAM_BLOCK_TILE)){
					vram[voff] = pgm_read_byte(&ground_map[voff]);
					if(voff >= (SCREEN_TILES_V-2*SCREEN_TILES_H)){
						// optional: extra effects on near-lava placements
					}
					break;
				}
				vram[voff] = pgm_read_byte(&star_map[voff]);//restore BG above existing ground
				voff += VRAM_TILES_H;
			}
			CheckPlayerHitColumn(beam_v_x);
			for(u8 p=0; p<=pmax; p++){//increment score for live players
				if(pstate[p] >= STATE_DEAD)
					continue;
				if(pscore[p] < 65535)
					pscore[p]++;
			}
		}

		// --- choose a new column safely ---
		u8 attempts = 32;
		u8 new_x = 255;
		u16 base = (u16)(SCREEN_TILES_V-2)*(u16)VRAM_TILES_H;

		// 1) random tries
		while(attempts--){
			u8 x = 1+(GetPrngNumber(0)%(SCREEN_TILES_H-2));

			if(beam_vw_x[0] != 255){
				// if you want "no overlap with wide beams", re-enable checks here
				// if(x == beam_vw_x[0] || x == beam_vw_x[0]+1 ||
				//    x == beam_vw_x[1] || x == beam_vw_x[1]+1)
				// 	continue;
			}

			u8 t = vram[base + x];
			if(t >= (RAM_TILES_COUNT+FIRST_GROUND_TILE) && t <= (RAM_TILES_COUNT+LAST_GROUND_TILE)){
				new_x = x;
				break;
			}
		}

		// 2) fallback: scan left or right if random failed
		if(new_x == 255){
			if(GetPrngNumber(0) & 1){
				// left -> right
				for(u8 x=1; x<SCREEN_TILES_H-1; x++){
					u8 t = vram[base + x];
					if(t >= (RAM_TILES_COUNT+FIRST_GROUND_TILE) && t <= (RAM_TILES_COUNT+LAST_GROUND_TILE)){
						new_x = x;
						break;
					}
				}
			}else{
				// right -> left
				for(s8 x=(s8)(SCREEN_TILES_H-2); x>=1; x--){
					u8 t = vram[base + (u8)x];
					if(t >= (RAM_TILES_COUNT+FIRST_GROUND_TILE) && t <= (RAM_TILES_COUNT+LAST_GROUND_TILE)){
						new_x = (u8)x;
						break;
					}
				}
			}
		}

		beam_v_x = new_x;

		// If we still didn't find anything, cancel this cycle so we don't
		// animate with an invalid column.
		if(beam_v_x == 255)
			beam_v_next = 0;

	}else{//update already placed beam

		beam_v_next--;
		u8 beam_v_f = (RAM_TILES_COUNT+FIRST_V_BEAM_TILE)+(beam_v_next>>3);//((beam_v_next>>3)%NUM_V_BEAM_TILES);
		u16 voff = beam_v_x;
		//u8 beam_v_t;
		for(u8 y=0; y<SCREEN_TILES_V-1; y++){
			u8 t = vram[voff+VRAM_TILES_H];
			if(t >= (RAM_TILES_COUNT+FIRST_GROUND_TILE) && t <= (RAM_TILES_COUNT+LAST_GROUND_TILE))
				break;
			vram[voff] = beam_v_f;
			voff += VRAM_TILES_H;
		}
		vram[voff] = (RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE)+((global_frame>>2)%NUM_BEAM_BLOCK_TILES);
	}
//8,14,20,
//8,18,20,26,
//8,16,22,28,36,40,
//8,16,
//8,14,18,20,30,34,38,40,44,48(both),52,54,
//8,14,18,20,22,26,30,34,38,42(both),46(both),50,52,56(both),
//[0],6,[10],12,   [14],18,[22],26,    [30],
//10,4,8,8,
//6,6,8,
//8,12,16,  20(both),24, 28,30,32, 34,36,38, 40,42,44, 48(both),52, 56(both),60(both),
//~12,8,8,
	////////////////////////////////////////////////////////////////////////////////////////
	////////Vertical Beam Tall(starting at 8, then 33,43,53; always simultaneous), 2 vertical blocks
	////////can fall directly on water
	////////////////////////////////////////////////////////////////////////////////////////

	////////////////////////////////////////////////////////////////////////////////////////////////
	////////Vertical Beam Wide(starting at 23, then 33,43,53; always simultaneous), 2 horizontal blocks
	////////can fall directly on water
	////////////////////////////////////////////////////////////////////////////////////////////////

	if(beam_vw_next){
		if(--beam_vw_next && beam_vw_next <= (64*3)){//update active beam
			u8 beam_vw_f = (RAM_TILES_COUNT+FIRST_V_BEAM_TILE)+((beam_vw_next/3)>>3);//((beam_vw_next>>3)%NUM_V_BEAM_TILES);
			for(u8 i=0; i<2; i++){//2 sets
				for(u8 j=0; j<2; j++){//2 blocks wide
					u16 voff = beam_vw_x[i]+j;
					for(u8 y=0; y<SCREEN_TILES_V-1; y++){
						u8 t = vram[voff+VRAM_TILES_H];
						if(t >= (RAM_TILES_COUNT+FIRST_GROUND_TILE) && t <= (RAM_TILES_COUNT+LAST_GROUND_TILE))
							break;
						t = vram[voff];
						if(t >= (RAM_TILES_COUNT+FIRST_LAVA_TILE) && t <= (RAM_TILES_COUNT+LAST_LAVA_TILE))
							break;
						vram[voff] = beam_vw_f;
						voff += VRAM_TILES_H;
					}
					vram[voff] = (RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE)+((global_frame>>2)%NUM_BEAM_BLOCK_TILES);
				}
			}
		}
	}else{//place block at last position and test hit against player; otherwise setup the new target x/y position
		beam_vw_next = (64*10);

		if(beam_vw_x[0] != 255){
			for(u8 i=0; i<2; i++){//clean up old beams
				for(u8 j=0; j<2; j++){
					u16 voff = beam_vw_x[i]+j;
					for(u8 y=0; y<SCREEN_TILES_V-1; y++){
						u8 t = vram[voff];
						if(t >= (RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE) && t <= (RAM_TILES_COUNT+LAST_BEAM_BLOCK_TILE)){
							vram[voff] = pgm_read_byte(&ground_map[voff]);//place new tile above existing ground
							break;
						}
						vram[voff] = pgm_read_byte(&star_map[voff]);
						voff += VRAM_TILES_H;
					}
					CheckPlayerHitColumn(beam_vw_x[i]+j);
				}
			}
		}
		beam_vw_x[0] = beam_vw_x[1] = 255;
		while(1){
			for(u8 i=0; i<2; i++){
				if(beam_vw_x[i] != 255)
					continue;
				beam_vw_x[i] = 1+(GetPrngNumber(0)%(SCREEN_TILES_H-3));
				if(beam_vw_x[i]+0 == beam_v_x || beam_vw_x[i]+1 == beam_v_x){//don't overlap other vertical beams
					beam_vw_x[i] = 255;
					continue;
				}
				break;
			}
			if(beam_vw_x[0] != 255 && beam_vw_x[1] != 255)
				break;
		}

	}

	////////////////////////////////////////////////////////////////////////////////////////////////
	////////Horizontal Beam(starting at 30s then every 15s, lasting 2s), eliminate entire horizontal block row(drawn last)
	////////can fall directly on water
	////////////////////////////////////////////////////////////////////////////////////////////////

	if(!beam_h_next){//set it up(this is the only beam that overlaps blocks)

		beam_h_next = 6*60;
		if(beam_h_y != 255){//clean up old beam
			DropTilesAbove(beam_h_y);
			CheckPlayerHitRow(beam_h_y);
		}
		u16 voff = 0;
		for(u8 y=0; y<SCREEN_TILES_V-1; y++){//find highest ground point(avoid lava due to tile considerations..)
			beam_h_y = y;
			for(u8 x=0; x<SCREEN_TILES_H; x++){
				u8 t = vram[voff++];
				if(t >= RAM_TILES_COUNT+FIRST_GROUND_TILE && t <= RAM_TILES_COUNT+LAST_GROUND_TILE){
					y = SCREEN_TILES_V;//end y
					break;
				}
			}
		}
		beam_h_y += (GetPrngNumber(0)%(SCREEN_TILES_V-(1+beam_h_y)));//add offset from highest ground point
//beam_h_y = SCREEN_TILES_V-2;
	}else{
		if(--beam_h_next && beam_h_next <= (64*3)){//update active beam
			if(beam_h_y != 255){
				u8 beam_h_f = (RAM_TILES_COUNT+FIRST_H_BEAM_TILE)+(beam_h_next>>5);
				u8 beam_h_gf = (beam_h_next>>6);
				u16 voff = beam_h_y*VRAM_TILES_H;

				for(u8 x=0; x<SCREEN_TILES_H; x++){
					u8 t = vram[voff];
					if(t >= RAM_TILES_COUNT+FIRST_GROUND_TILE && t <= RAM_TILES_COUNT+FIRST_GROUND_TILE+NUM_GROUND_UNIQUE_TILES){
						t -= RAM_TILES_COUNT+FIRST_GROUND_TILE;
						t *= NUM_GROUND_BEAM_FRAMES;
						vram[voff] = RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE+t+beam_h_gf;
					}else if(t >= RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE && t <= RAM_TILES_COUNT+LAST_GROUND_BEAM_TILE){
						t -= RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE;//0-11
						t /= NUM_GROUND_BEAM_FRAMES;//0-2
						t *= NUM_GROUND_BEAM_FRAMES;
						vram[voff] = RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE+t+beam_h_gf;
					}else{//stars or pure beam tile?
						vram[voff] = beam_h_f;
					}
					voff++;
				}
			}
		}

	}

