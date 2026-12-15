/*
 * Copyright (C) 1998 Brainchild Design - http://brainchilddesign.com/
 * Copyright (C) 2001 Chuck Mason <cemason@users.sourceforge.net>
 * Copyright (C) 2002 Florian Schulze <crow@icculus.org>
 * Copyright (C) 2015 Côme Chilliet <come@chilliet.eu>
 *
 * This file is part of Jump 'n Bump.
 *
 * Jump 'n Bump is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "JumpnBump.h"


static void player_kill(u8 c1, u8 c2){
	if(player[c1].y_add >= 0){
		if(is_server)
			serverSendKillPacket(c1, c2);
	}else{
		if(player[c2].y_add < 0)
			player[c2].y_add = 0;
	}
}

/*
static void collision_check(){
	u8 c1 = 0, c2 = 0;
	s32 l1;

	for(u8 c3 = 0; c3 < 6; c3++){
		if(c3 == 0){
			c1 = 0;
			c2 = 1;
		}else if(c3 == 1){
			c1 = 0;
			c2 = 2;
		}else if(c3 == 2){
			c1 = 0;
			c2 = 3;
		}else if(c3 == 3){
			c1 = 1;
			c2 = 2;
		}else if(c3 == 4){
			c1 = 1;
			c2 = 3;
		}else if(c3 == 5){
			c1 = 2;
			c2 = 3;
		}
		if(!(player_enabled&(1<<c1)) || !(player_enabled&(1<<c2)))
			continue;

		if(labs(player[c1].x - player[c2].x) < (12L << 16) && labs(player[c1].y - player[c2].y) < (12L << 16)){
			if((labs(player[c1].y - player[c2].y) >> 16) > 5){
				if(player[c1].y < player[c2].y){
					player_kill(c1,c2);
				}else{
					player_kill(c2,c1);
				}
			}else{
				if(player[c1].x < player[c2].x){
					if(player[c1].x_add > 0)
						player[c1].x = player[c2].x - (12L << 16);
					else if(player[c2].x_add < 0)
						player[c2].x = player[c1].x + (12L << 16);
					else{
						player[c1].x -= player[c1].x_add;
						player[c2].x -= player[c2].x_add;
					}
					l1 = player[c2].x_add;
					player[c2].x_add = player[c1].x_add;
					player[c1].x_add = l1;
					if(player[c1].x_add > 0)
						player[c1].x_add = -player[c1].x_add;
					if(player[c2].x_add < 0)
						player[c2].x_add = -player[c2].x_add;
				}else{
					if(player[c1].x_add > 0)
						player[c2].x = player[c1].x - (12L << 16);
					else if(player[c2].x_add < 0)
						player[c1].x = player[c2].x + (12L << 16);
					else{
						player[c1].x -= player[c1].x_add;
						player[c2].x -= player[c2].x_add;
					}
					l1 = player[c2].x_add;
					player[c2].x_add = player[c1].x_add;
					player[c1].x_add = l1;
					if(player[c1].x_add < 0)
						player[c1].x_add = -player[c1].x_add;
					if(player[c2].x_add > 0)
						player[c2].x_add = -player[c2].x_add;
				}
			}
		}
	}
}
*/


static void collision_check(){
	for(u8 c1 = 0; c1 < MAX_PLAYERS; c1++){
		if(!(player_enabled & (1<<c1)))
			continue;

		player_t *p1 = &player[c1];
		if(p1->state & STATE_DEAD)
			continue;

		s32 x1 = p1->x >> 16;
		s32 y1 = p1->y >> 16;

		// Prefetch player1 ground tiles just once
		u8 row = (y1 + 16) >> 4;
		u8 below_mid = 0;
		if(row < 22){
			u8 col_mid = (x1 + 8) >> 4;
			below_mid = pgm_read_byte(&ban_map[row][col_mid]);
		}

		for(u8 c2 = c1 + 1; c2 < MAX_PLAYERS; c2++){
			if(!(player_enabled & (1<<c2)))
				continue;

			player_t *p2 = &player[c2];
			if(p2->state & STATE_DEAD)
				continue;

			s32 x2 = p2->x >> 16;
			s32 y2 = p2->y >> 16;

			// Compute horizontal & vertical deltas once
			s16 dx = x1 - x2;
			if(dx < 0) dx = -dx;
			if(dx >= 14) continue; // no overlap

			s16 dy = y1 - y2;
			if(dy < 0) dy = -dy;
			if(dy >= 20) continue;

			// If both players overlap horizontally and vertically → collision
			if(dx < 14 && dy < 20){
				// Bounce if hitting from above
				if(y1 < y2){
					if(!(p1->state & STATE_DEAD)){
						p1->y_add = -180000L;
						p1->state |= STATE_JUMP_ABORT;
					}
					if(!(p2->state & STATE_DEAD)){
						kill_player(c2);
					}
				}else{
					if(!(p2->state & STATE_DEAD)){
						p2->y_add = -180000L;
						p2->state |= STATE_JUMP_ABORT;
					}
					if(!(p1->state & STATE_DEAD)){
						kill_player(c1);
					}
				}
			}
		}

		// Handle player vs. environment collisions
		if(below_mid == BAN_SOLID || below_mid == BAN_SPRING){
			if(p1->y_add > 0){
				p1->y_add = 0;
				p1->y = (y1 & ~15) << 16; // snap to tile boundary
			}
		}
	}
}


void Init(){
	ClearVram();
	FadeOut(1,0);
	GetPrngNumber(GetTrueRandomSeed());
	if(GetPrngNumber(0) == 0)
		GetPrngNumber(0xACE);

	InitMusicPlayer(patches);
	SetMasterVolume(JNB_MASTER_VOLUME);
	SetTileTable(tile_data);
	SetSpritesTileBank(0, sprite_data);

	sd.bufp = &(ram_tiles[0]);
	u8 res = FS_Init(&sd);
	if(res){
		Print((SCREEN_TILES_H/2)-8,(SCREEN_TILES_V/2)-1,PSTR("SD MOUNT FAILED"));
		goto INIT_FAIL;
	}

	if(!SpiRamInit()){
		Print((SCREEN_TILES_H/2)-8,(SCREEN_TILES_V/2)-1,PSTR("SPI RAM MISSING"));
		goto INIT_FAIL;
	}
	u8 bank_count;
	SpiRamWriteU8(0,0,0xFF);
	for(bank_count=0; bank_count<128; bank_count++){
		SpiRamSeqWriteStart(bank_count, 0xFFFF);
		SpiRamSeqReadStart(bank_count, 0xFFFF);
		SpiRamSeqReadEnd();
		SpiRamSeqWriteEnd();
		if(SpiRamReadU8(0,0)==0) break;
	}
	bank_count++;
	detected_ram = (u32)(bank_count*(64UL*1024UL));
	if(detected_ram < JNB_REQUIRED_RAM){
		if(detected_ram == < JNB_MIN_RAM){
			Print(4,9,PSTR( "MINIMUM OF 128K SPI RAM"));
			Print(9,11,PSTR("IS REQUIRED"));
			goto INIT_FAIL;
		}
#if (JNB_REQUIRED_RAM == 512UL*1024UL)
		//otherwise this is upper version, user can load a lesser version
		PrintInt(4,7,(u32)(detected_ram/1024UL),1);
		Print(9,7,PSTR("K DETECTED"));
		Print(4,9,PSTR("THIS VERSION REQUIRES"));
		PrintInt(4,11,(u32)(reqiured_ram/1024UL),1);
		Print(9,11,PSTR("K OF RAM."));
		Print(4,14,PSTR("PRESS X/MLB TO LOAD"));
		Print(4,16,PSTR("128K VERSION JNB_128K.UZE"));
		Print(4,19,PSTR("PRESS A/MRB TO REBOOT"));
		while(ReadJoypad(0) & 0b0000111111111111);
		while(1){
			if(ReadJoypad(0) & BTN_X){
				u32 file_pos = FS_Find(&sd,
					((u16)('J')<<8)|('N'),
					((u16)('B')<<8)|('_'),
					((u16)('1')<<8)|('2'),
					((u16)('8')<<8)|('K'),
					((u16)('U')<<8)|('Z'),
					((u16)('E')<<8)|0);
				if(file_pos == 0U){
					Print(3,21,PSTR("ERROR: JNB_128K.UZE NOT FOUND"));
					goto INIT_FAIL;
				}
				FS_Select_Cluster(&sd, file_pos);
				Bootld_Request(&sd);//load new ROM
			}else if(ReadJoypad(0) & BTN_A)
				goto INIT_FAIL_NO_WAIT;
		}
#endif
	}

#if (JNB_REQUIRED_RAM == 512UL*1024UL)
 	u32 file_pos = FS_Find(&sd,
		((u16)('J')<<8)|('N'),
		((u16)('B')<<8)|('_'),
		((u16)('5')<<8)|('1'),
		((u16)('2')<<8)|('K'),
		((u16)('U')<<8)|('Z'),
		((u16)('E')<<8)|0);
#else
 	u32 file_pos = FS_Find(&sd,
		((u16)('J')<<8)|('N'),
		((u16)('B')<<8)|('_'),
		((u16)('1')<<8)|('2'),
		((u16)('8')<<8)|('K'),
		((u16)('U')<<8)|('Z'),
		((u16)('E')<<8)|0);
#endif
	if(file_pos == 0U){
		UMPrint(3,cony++,PSTR("ERROR: FILE NOT FOUND"));
		goto INIT_FAIL;
	}

	return;

INIT_FAIL:
	WaitVsync(240);
INIT_FAIL_NO_WAIT:
	SoftReset();
	return 0;
}

int main(){
	Init();

GAME_START:
	game_state = GS_SOUND_FADE_IN;
	SetMasterVolume(0);
	StartSong(mus_bump);
	FadeIn(3,0);
GAME_LOOP:
	
	if((key_pressed(1) == 1)){
		if(is_net){
			if(is_server)
				serverTellEveryoneGoodbye();
			else
				tellServerGoodbye();
			
		}
		game_state |= GS_ROUND_END;
		game_state &= ~GS_SOUND_FADE_IN;
	}

	if(is_net){
		if(is_server)
			update_players_from_clients();
		else if(!update_players_from_server())	//got BYE packet?
			break;
	}

	steer_players();
	collision_check();
	update_objects();

	/////u8 c2 = 0;

	if((game_state & GS_SOUND_FADE_IN)){
		u8 mvol = GetMasterVolume();
		if(mvol < JNB_MASTER_VOLUME){
			mvol += JNB_MASTER_VOLUME/60;
			if(mvol > JNB_MASTER_VOLUME)
				mvol = JNB_MASTER_VOLUME;
			SetMasterVolume(mvol);
		}
	}else{
		u8 mvol = GetMasterVolume();
		if(mvol > 0){
			if(mvol < JNB_MASTER_VOLUME/60)
				mvol = 0;
			else
				mvol -= JNB_MASTER_VOLUME/60;
			SetMasterVolume(mvol);
		}
	}

	if(fade_flag == 0 && (game_state & GS_ROUND_END))
		goto SCORE_BOARD;

	if(is_net){
		if( !(player[client_player_num].state & STATE_DEAD) &&
			((	player[client_player_num].state & STATE_LEFT) ||
			(	player[client_player_num].state & STATE_RIGHT) ||
			(	player[client_player_num].state & STATE_UP) ||
			(	!(player[client_player_num].state & STATE_JUMP_READY))
			)){
				tellServerNewPosition();
			}
			if((server_said_bye) || ((fade_flag == 0) && (game_state&GS_ROUND_END)))
				break;

		}else if((fade_flag == 0) && (game_state&GS_ROUND_END))
			break;
	WaitVsync(1);
	goto GAME_LOOP;

SCORE_BOARD:

}


static void player_action_left(u8 c1){
	s16 s1 = (player[c1].x >> 16);
	s16 s2 = (player[c1].y >> 16);
	u8 below_left = BM(s1, s2 + 16);
	u8 below = BM(s1 + 8, s2 + 16);
	u8 below_right = BM(s1 + 15, s2 + 16);

	if(below == BAN_ICE){
		if(player[c1].x_add > 0)
			player[c1].x_add -= 1024;
		else
			player[c1].x_add -= 768;
	}else if((below_left != BAN_SOLID && below_right == BAN_ICE) || (below_left == BAN_ICE && below_right != BAN_SOLID)){
		if(player[c1].x_add > 0)
			player[c1].x_add -= 1024;
		else
			player[c1].x_add -= 768;
	}else{
		if(player[c1].x_add > 0){
			player[c1].x_add -= 16384;
			if(player[c1].x_add > -98304L && !(player[c1].state & STATE_IN_WATER) && below == BAN_SOLID)
				add_object(OBJ_SMOKE, (player[c1].x >> 16) + 2 + (GetPrngNumber(0)%9), (player[c1].y >> 16) + 13 + (GetPrngNumber(0)%5), 0, -16384 - (GetPrngNumber(0)%8192), OBJ_ANIM_SMOKE, 0);
		}else
			player[c1].x_add -= 12288;
	}
	if(player[c1].x_add < -98304L)
		player[c1].x_add = -98304L;
	player[c1].state |= STATE_DIR;
	if(player[c1].anim == 0){
		player[c1].anim = 1;
		player[c1].frame = 0;
		player[c1].frame_tick = 0;
		////player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
	}
}


static void player_action_right(u8 c1){
	s16 s1 = (player[c1].x >> 16);
	s16 s2 = (player[c1].y >> 16);
	u8 below_left = BM(s1, s2 + 16);
	u8 below = BM(s1 + 8, s2 + 16);
	u8 below_right = BM(s1 + 15, s2 + 16);

	if(below == BAN_ICE){
		if(player[c1].x_add < 0)
			player[c1].x_add += 1024;
        	else
			player[c1].x_add += 768;
	}else if((below_left != BAN_SOLID && below_right == BAN_ICE) || (below_left == BAN_ICE && below_right != BAN_SOLID)){
		if(player[c1].x_add > 0)
			player[c1].x_add += 1024;
		else
			player[c1].x_add += 768;
	}else{
		if(player[c1].x_add < 0){
			player[c1].x_add += 16384;
			if(player[c1].x_add < 98304L && !(player[c1].state & STATE_IN_WATER) && below == BAN_SOLID)
				add_object(OBJ_SMOKE, (player[c1].x >> 16) + 2 + (GetPrngNumber(0)%9), (player[c1].y >> 16) + 13 + (GetPrngNumber(0)%5), 0, -16384 - (GetPrngNumber(0)%8192), OBJ_ANIM_SMOKE, 0);
	}else
			player[c1].x_add += 12288;
	}
	if(player[c1].x_add > 98304L)
		player[c1].x_add = 98304L;
	player[c1].state &= ~STATE_DIR;
	if(player[c1].anim == 0){
		player[c1].anim = 1;
		player[c1].frame = 0;
		player[c1].frame_tick = 0;
		////player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
	}
}

/*
u8 map_tile(s32 pos_x, s32 pos_y){
	pos_x = pos_x >> 4;
	pos_y = pos_y >> 4;

	if(pos_x < 0 || pos_x >= 17 || pos_y < 0 || pos_y >= 22)
		return BAN_VOID;

	return pgm_read_byte(&ban_map[pos_y][pos_x]);
}
*/
#define MAP_TILE(px, py) \
    (((px>>4)<0||(px>>4)>=17||(py>>4)<0||(py>>4)>=22) ? BAN_VOID : pgm_read_byte(&ban_map[py>>4][px>>4]))


/*
static void cpu_move(u8 p){
	u8 target = 255;
	s32 nearest_distance = -1;

	for(u8 j = 0; j < MAX_PLAYERS; j++){//get nearest target
		s32 deltax, deltay;

		if(p == j || !(player_enabled&(1<<j)))
			continue;

		deltax = player[j].x - player[p].x;
		deltay = player[j].y - player[p].y;
		s32 players_distance = deltax*deltax + deltay*deltay;

		if(players_distance < nearest_distance || nearest_distance == -1){
			target = j;
			nearest_distance = players_distance;
		}
	}

	if(target == 255)
		continue;

	s32 cx = player[p].x >> 16;
	s32 cy = player[p].y >> 16;
	s32 tx = player[target].x >> 16;
	s32 ty = player[target].y >> 16;

	if(tx > cx){//default: chase target on X axis(override later if necessary)
		ai_pad = BTN_RIGHT;
	}else{
		ai_pad = BTN_LEFT;
	}

	if((cy - ty) < 32 && (cy - ty) > 0 && (tx - cx) < 32+8 && (tx - cx) > -32){//must fall to hit target?
		ai_pad ^= (BTN_LEFT|BTN_RIGHT);
	}else if((tx - cx) < 4+8 && (tx - cx) > -4){//close enough to stop x tracking/jitter?
		ai_pad &= ~(BTN_LEFT|BTN_RIGHT);
	}

	//Y-axis movement
	if(MAP_TILE(cx, cy+16) != BAN_VOID && (player[p].last_pad & BTN_UP){//must release so we can jump again
		ai_pad ^= ~BTN_UP;

	}else if(MAP_TILE(cx, cy-8) != BAN_VOID && MAP_TILE(cur_posx, cur_posy-8) != BAN_WATER){
		ai_pad &= ~ BTN_UP;//don't jump if there is something over it
	}else if(MAP_TILE(cx-(lm*8)+(rm*16), cy) != BAN_VOID && MAP_TILE(cx-(lm*8)+(rm*16), cy) != BAN_WATER && cx > 16 && cx < (352-16-8))//obstacle?
		ai_pad |= BTN_UP;
	}else if((players[p].last_pad&BTN_UP) && (MAP_TILE(cur_posx-(lm*8)+(rm*16), cur_posy+8) != BAN_VOID && MAP_TILE(cur_posx-(lm*8)+(rm*16), cur_posy+8) != BAN_WATER)){
			ai_pad |= BTN_UP;//makes it possible to jump over 2 tiles
	}else if((cy - ty) < 32 && (cy - ty) > 0 && (tx - cx) < 32+8 && (tx - cx) > -32){//don't jump, run away
		ai_pad &= ~BTN_UP;
	}else if(ty <= cy){//target on the upper side
		ai_pad |= BTN_UP;
	}else{//target below
		ai_pad &= ~BTN_UP;
	}
}
*/

static void cpu_move(u8 p){
	u8 target = 255;
	s32 nearest_distance = INT32_MAX;

	for(u8 j = 0; j < MAX_PLAYERS; j++){	//find closest target
		if(p == j || !(player_enabled & (1 << j)))
			continue;

		s32 dx = player[j].x - player[p].x;
		s32 dy = player[j].y - player[p].y;
		s32 dist2 = dx * dx + dy * dy;

		if(dist2 < nearest_distance){
			nearest_distance = dist2;
			target = j;
		}
	}

	if(target == 255)
		return;

	s32 cx = player[p].x >> 16;	//get pixel coordinates
	s32 cy = player[p].y >> 16;
	s32 tx = player[target].x >> 16;
	s32 ty = player[target].y >> 16;

	u16 ai_pad = (tx > cx) ? BTN_RIGHT : BTN_LEFT;	//by default, chase target horizontally

	s32 dx = tx - cx;
	if(dx > -12 && dx < 12)
		ai_pad &= ~(BTN_LEFT | BTN_RIGHT);

	s32 dy = cy - ty;
	if(dy > 0 && dy < 32 && dx > -(32 + 8) && dx < (32 + 8))
		ai_pad &= ~(BTN_LEFT | BTN_RIGHT);

	u8 below = MAP_TILE(cx, cy + 16);
	u8 above = MAP_TILE(cx, cy - 8);

	if((player[p].last_pad & BTN_UP) && below != BAN_VOID){	//if we are holding BTN_UP and on the ground, let go
		ai_pad &= ~BTN_UP;
	}else if(above != BAN_VOID && above != BAN_WATER){
		ai_pad &= ~BTN_UP;
	}else{
		s32 lm = (ai_pad & BTN_LEFT) ? 1 : 0;
		s32 rm = (ai_pad & BTN_RIGHT) ? 1 : 0;

		s32 lookx = cx - (lm * 8) + (rm * 16);
		if(lookx > 16 && lookx < (352 - 16 - 8)){	//look for obstacle to jump over
			u8 ahead = map_tile(lookx, cy);
			if(ahead != BAN_VOID && ahead != BAN_WATER)
				ai_pad |= BTN_UP;
		}
	}

	if(ty <= cy)
		ai_pad |= BTN_UP;
	else
		ai_pad &= ~BTN_UP;

	player[p].ai_pad = ai_pad;
}


/*
static void steer_players(){
	s32 s1 = 0, s2 = 0;

	update_player_actions();

	for(u8 c1 = 0; c1 < MAX_PLAYERS; c1++){
		if(!(player_enabled&(1<<c1)))
			continue;
		if((ai&(1<<c1)))
			cpu_move(c1);

		if(!(player[c1].state & STATE_DEAD)){

			if((player[c1].state & STATE_LEFT) && (player[c1].state & STATE_RIGHT)){
				if(!(player[c1].state & STATE_DIR)){
					if((player[c1].state & STATE_RIGHT)){
						player_action_right(c1);
					}
				}else{
					if((player[c1].state & STATE_LEFT)){
						player_action_left(c1);
					}
				}
			}else if((player[c1].state & STATE_LEFT)){
				player_action_left(c1);
			}else if((player[c1].state & STATE_RIGHT)){
				player_action_right(c1);
			}else{//////////redundant??? if(!(player[c1].state & STATE_LEFT) && !(player[c1].state & STATE_RIGHT)){
				u8 below_left, below, below_right;

				s1 = (player[c1].x >> 16);
				s2 = (player[c1].y >> 16);
				below_left = BM(s1, s2 + 16);
				below = BM(s1 + 8, s2 + 16);
				below_right = BM(s1 + 15, s2 + 16);
				if(below == BAN_SOLID || below == BAN_SPRING || (((below_left == BAN_SOLID || below_left == BAN_SPRING) && below_right != BAN_ICE) || (below_left != BAN_ICE && (below_right == BAN_SOLID || below_right == BAN_SPRING)))){
					if(player[c1].x_add < 0){
						player[c1].x_add += 16384;
						if(player[c1].x_add > 0)
							player[c1].x_add = 0;
					}else{
						player[c1].x_add -= 16384;
						if(player[c1].x_add < 0)
							player[c1].x_add = 0;
					}
					if(player[c1].x_add != 0 && BM((s1 + 8), (s2 + 16)) == BAN_SOLID)
						add_object(OBJ_SMOKE, (player[c1].x >> 16) + 2 + (GetPrngNumber(0)%9), (player[c1].y >> 16) + 13 + (GetPrngNumber(0)%5), 0, -16384 - (GetPrngNumber(0)%8192), OBJ_ANIM_SMOKE, 0);
				}
				if(player[c1].anim == 1){
					player[c1].anim = 0;
					player[c1].frame = 0;
					player[c1].frame_tick = 0;
					player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
				}
			}
			if(!(cheats & CHEAT_JETPACK)){
				if((cheats & CHEAT_POGOSTICK) || ((player[c1].state & STATE_JUMP_READY) && (player[c1].state & STATE_UP))){
					s1 = (player[c1].x >> 16);
					s2 = (player[c1].y >> 16);
					if(s2 < -16)
						s2 = -16;
					if(BM(s1, (s2 + 16)) == BAN_SOLID || BM(s1, (s2 + 16)) == BAN_ICE || BM((s1 + 15), (s2 + 16)) == BAN_SOLID || BM((s1 + 15), (s2 + 16)) == BAN_ICE){//jump
						player[c1].y_add = -280000L;
						player[c1].anim = 2;
						player[c1].frame = 0;
						player[c1].frame_tick = 0;
						player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
						player[c1].state &= ~STATE_JUMP_READY;
						player[c1].state |= STATE_JUMP_ABORT;
						TriggerFx((cheats & CHEAT_POGOSTICK)?SFX_SPRING:SFX_JUMP, 255, 1););
					}
					if(GET_BAN_MAP_IN_WATER(s1, s2)){//jump out of water
						player[c1].y_add = -196608L;
						player[c1].state &= ~(STATE_IN_WATER|STATE_JUMP_READY);
						player[c1].anim = 2;
						player[c1].frame = 0;
						player[c1].frame_tick = 0;
						player[c1]. = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
						player[c1].state |= STATE_JUMP_ABORT;
						TriggerFx((cheats & CHEAT_POGOSTICK)?SFX_SPRING:SFX_JUMP, 255, 1);
					}
				}
				if(!(cheats & CHEAT_POGOSTICK) && !(player[c1].state & STATE_UP)){//fall down by gravity
					player[c1].state |= STATE_JUMP_READY;
					if((player[c1].state & STATE_IN_WATER) && player[c1].y_add < 0 && (player[c1].state & STATE_JUMP_ABORT)){
						player[c1].y_add += (cheats & CHEAT_GRAVITY)?16384:32768;
						if(player[c1].y_add > 0)
							player[c1].y_add = 0;
					}
				}
			}else{//with jetpack
				if(player[c1].state & STATE_UP){
					player[c1].y_add -= 16384;
					if(player[c1].y_add < -400000L)
						player[c1].y_add = -400000L;
					if(GET_BAN_MAP_IN_WATER(s1, s2))
						player[c1].state &= ~STATE_IN_WATER;
					if((GetPrngNumber(0)%100) < 50)
						add_object(OBJ_SMOKE, (player[c1].x >> 16) + 6 + (GetPrngNumber(0)%5), (player[c1].y >> 16) + 10 + (GetPrngNumber(0)%5), 0, 16384 + (GetPrngNumber(0)%8192), OBJ_ANIM_SMOKE, 0);
				}
			}

			player[c1].x += player[c1].x_add;
			if((player[c1].x >> 16) < 0){
				player[c1].x = 0;
				player[c1].x_add = 0;
			}
			if((player[c1].x >> 16) + 15 > 351){
				player[c1].x = 336L << 16;
				player[c1].x_add = 0;
			}
			{
				if(player[c1].y > 0){
					s2 = (player[c1].y >> 16);
				}else{//check top line only
					s2 = 0;
				}

				s1 = (player[c1].x >> 16);
				if(BM(s1, s2) == BAN_SOLID || BM(s1, s2) == BAN_ICE || BM(s1, s2) == BAN_SPRING || BM(s1, (s2 + 15)) == BAN_SOLID || BM(s1, (s2 + 15)) == BAN_ICE || BM(s1, (s2 + 15)) == BAN_SPRING){
					player[c1].x = (((s1 + 16) & 0xfff0)) << 16;
					player[c1].x_add = 0;
				}

				s1 = (player[c1].x >> 16);
				if(BM((s1 + 15), s2) == BAN_SOLID || BM((s1 + 15), s2) == BAN_ICE || BM((s1 + 15), s2) == BAN_SPRING || BM((s1 + 15), (s2 + 15)) == BAN_SOLID || BM((s1 + 15), (s2 + 15)) == BAN_ICE || BM((s1 + 15), (s2 + 15)) == BAN_SPRING){
					player[c1].x = (((s1 + 16) & 0xfff0) - 16) << 16;
					player[c1].x_add = 0;
				}
			}

			player[c1].y += player[c1].y_add;

			s1 = (player[c1].x >> 16);
			s2 = (player[c1].y >> 16);
			if(s2 < 0)
				s2 = 0;
			if(BM((s1 + 8), (s2 + 15)) == BAN_SPRING || ((BM(s1, (s2 + 15)) == BAN_SPRING && BM((s1 + 15), (s2 + 15)) != BAN_SOLID) || (BM(s1, (s2 + 15)) != BAN_SOLID && BM((s1 + 15), (s2 + 15)) == BAN_SPRING))){
				player[c1].y = ((player[c1].y >> 16) & 0xfff0) << 16;
				player[c1].y_add = -400000L;
				player[c1].anim = 2;
				player[c1].frame = 0;
				player[c1].frame_tick = 0;
				player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
				player[c1].state &= ~(STATE_JUMP_READY|STATE_JUMP_ABORT);
				for(u8 c2 = 0; c2 < MAX_OBJECTS; c2++){
					if(objects[c2].used == 1 && objects[c2].type == OBJ_SPRING){
						if(BM((s1 + 8), (s2 + 15)) == BAN_SPRING){
							if((objects[c2].x >> 20) == ((s1 + 8) >> 4) && (objects[c2].y >> 20) == ((s2 + 15) >> 4)){
								objects[c2].frame = 0;
								objects[c2].ticks = object_anims[objects[c2].anim].frame[objects[c2].frame].ticks;
								objects[c2].image = object_anims[objects[c2].anim].frame[objects[c2].frame].image;
								break;
							}
						}else{
							if(BM(s1, (s2 + 15)) == BAN_SPRING){
								if((objects[c2].x >> 20) == (s1 >> 4) && (objects[c2].y >> 20) == ((s2 + 15) >> 4)){
									objects[c2].frame = 0;
									objects[c2].ticks = object_anims[objects[c2].anim].frame[objects[c2].frame].ticks;
									objects[c2].image = object_anims[objects[c2].anim].frame[objects[c2].frame].image;
									break;
								}
							}else if(BM((s1 + 15), (s2 + 15)) == BAN_SPRING){
								if((objects[c2].x >> 20) == ((s1 + 15) >> 4) && (objects[c2].y >> 20) == ((s2 + 15) >> 4)){
									objects[c2].frame = 0;
									objects[c2].ticks = object_anims[objects[c2].anim].frame[objects[c2].frame].ticks;
									objects[c2].image = object_anims[objects[c2].anim].frame[objects[c2].frame].image;
									break;
								}
							}
						}
					}
				}
				TriggerFx(SFX_SPRING, 255,1);
			}
			s1 = (player[c1].x >> 16);
			s2 = (player[c1].y >> 16);
			if(s2 < 0)
				s2 = 0;
			if(BM(s1, s2) == BAN_SOLID || BM(s1, s2) == BAN_ICE || BM(s1, s2) == BAN_SPRING || BM((s1 + 15), s2) == BAN_SOLID || BM((s1 + 15), s2) == BAN_ICE || BM((s1 + 15), s2) == BAN_SPRING){
				player[c1].y = (((s2 + 16) & 0xfff0)) << 16;
				player[c1].y_add = 0;
				player[c1].anim = 0;
				player[c1].frame = 0;
				player[c1].frame_tick = 0;
				player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
			}
			s1 = (player[c1].x >> 16);
			s2 = (player[c1].y >> 16);
			if(s2 < 0)
				s2 = 0;
			if(BM((s1 + 8), (s2 + 8)) == BAN_WATER){
				if(!(player[c1].state & STATE_IN_WATER)){//just entered water
					player[c1].state |= STATE_IN_WATER;
					player[c1].anim = 4;
					player[c1].frame = 0;
					player[c1].frame_tick = 0;
					player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
					if(player[c1].y_add >= 32768){
						add_object(OBJ_SPLASH, (player[c1].x >> 16) + 8, ((player[c1].y >> 16) & 0xfff0) + 15, 0, 0, OBJ_ANIM_SPLASH, 0);

						TriggerFx(SFX_SPLASH, 255, 1);

					}
				}
				player[c1].y_add -= 1536;//slowly move up to the water surface
				if(player[c1].y_add < 0 && player[c1].anim != 5){
					player[c1].anim = 5;
					player[c1].frame = 0;
					player[c1].frame_tick = 0;
					player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
				}
				if(player[c1].y_add < -65536L)
					player[c1].y_add = -65536L;
				if(player[c1].y_add > 65535L)
					player[c1].y_add = 65535L;
				if(BM(s1, (s2 + 15)) == BAN_SOLID || BM(s1, (s2 + 15)) == BAN_ICE || BM((s1 + 15), (s2 + 15)) == BAN_SOLID || BM((s1 + 15), (s2 + 15)) == BAN_ICE){
					player[c1].y = (((s2 + 16) & 0xfff0) - 16) << 16;
					player[c1].y_add = 0;
				}
			}else if(BM(s1, (s2 + 15)) == BAN_SOLID || BM(s1, (s2 + 15)) == BAN_ICE || BM(s1, (s2 + 15)) == BAN_SPRING || BM((s1 + 15), (s2 + 15)) == BAN_SOLID || BM((s1 + 15), (s2 + 15)) == BAN_ICE || BM((s1 + 15), (s2 + 15)) == BAN_SPRING){
				player[c1].state |= STATE_IN_WATER;
				player[c1].y = (((s2 + 16) & 0xfff0) - 16) << 16;
				player[c1].y_add = 0;
				if(player[c1].anim != 0 && player[c1].anim != 1){
					player[c1].anim = 0;
					player[c1].frame = 0;
					player[c1].frame_tick = 0;
					player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
				}
			}else{
				if(!(player[c1].state & STATE_IN_WATER)){
					if(!(cheats & CHEAT_GRAVITY))
						player[c1].y_add += 12288;
					else
						player[c1].y_add += 6144;
					if(player[c1].y_add > 327680L)
						player[c1].y_add = 327680L;
				}else{
					player[c1].y = (player[c1].y & 0xffff0000) + 0x10000;
					player[c1].y_add = 0;
					player[c1].state &= ~STATE_IN_WATER;
				}
			}
			if(player[c1].y_add > 36864 && player[c1].anim != 3 && !(player[c1].state & STATE_IN_WATER)){
				player[c1].anim = 3;
				player[c1].frame = 0;
				player[c1].frame_tick = 0;
				player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
			}
		}

		player[c1].frame_tick++;
		if(player[c1].frame_tick >= player_anims[player[c1].anim].frame[player[c1].frame].ticks){
			player[c1].frame++;
			if(player[c1].frame >= player_anims[player[c1].anim].num_frames){
				if(player[c1].anim != 6)
					player[c1].frame = player_anims[player[c1].anim].restart_frame;
				else
					position_player(c1);
			}
			player[c1].frame_tick = 0;
		}
		player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
	}
}
*/

static void steer_players(){
	s32 s1 = 0, s2 = 0;
	u16 frame_rnd = GetPrngNumber(0);

	update_player_actions();

	for(u8 c1 = 0; c1 < MAX_PLAYERS; c1++){
		if(!(player_enabled & (1<<c1)))
			continue;

		if(ai & (1<<c1))
			cpu_move(c1);

		if(player[c1].state & STATE_DEAD)
			continue;

		s1 = player[c1].x >> 16;
		s2 = player[c1].y >> 16;

		// Prefetch three ground tiles once per player
		u8 below_left, below, below_right;
		u8 row = (s2 + 16) >> 4;
		if(row >= 22){
			below_left = below = below_right = BAN_VOID;
		}else{
			u8 col = s1 >> 4;
			u8 col_mid = (s1 + 8) >> 4;
			u8 col_right = (s1 + 15) >> 4;
			below_left  = pgm_read_byte(&ban_map[row][col]);
			below       = pgm_read_byte(&ban_map[row][col_mid]);
			below_right = pgm_read_byte(&ban_map[row][col_right]);
		}

		if((player[c1].state & STATE_LEFT) && (player[c1].state & STATE_RIGHT)){
			if(!(player[c1].state & STATE_DIR)){
				if(player[c1].state & STATE_RIGHT)
					player_action(c1, +1);
			}else{
				if(player[c1].state & STATE_LEFT)
					player_action(c1, -1);
			}
		}else if(player[c1].state & STATE_LEFT){
			player_action(c1, -1);
		}else if(player[c1].state & STATE_RIGHT){
			player_action(c1, +1);
		}else{
			if(below == BAN_SOLID || below == BAN_SPRING ||
			  (((below_left == BAN_SOLID || below_left == BAN_SPRING) && below_right != BAN_ICE) ||
			  (below_left != BAN_ICE && (below_right == BAN_SOLID || below_right == BAN_SPRING)))){
				if(player[c1].x_add < 0){
					player[c1].x_add += 16384;
					if(player[c1].x_add > 0)
						player[c1].x_add = 0;
				}else if(player[c1].x_add > 0){
					player[c1].x_add -= 16384;
					if(player[c1].x_add < 0)
						player[c1].x_add = 0;
				}
				if(player[c1].x_add && below == BAN_SOLID){
					u16 r = frame_rnd + (c1 * 37);
					add_object(OBJ_SMOKE,
						(player[c1].x >> 16) + 2 + (r & 7),
						(player[c1].y >> 16) + 13 + ((r >> 3) & 3),
						0,
						-16384 - ((r >> 5) & 8191),
						OBJ_ANIM_SMOKE, 0);
				}
			}
			if(player[c1].anim == 1){
				player[c1].anim = 0;
				player[c1].frame = 0;
				player[c1].frame_tick = 0;
				player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
			}
		}

		if(!(cheats & CHEAT_JETPACK)){
			if((cheats & CHEAT_POGOSTICK) || ((player[c1].state & STATE_JUMP_READY) && (player[c1].state & STATE_UP))){
				if(s2 < -16) s2 = -16;

				u8 jump_right = MAP_TILE(s1 + 15, s2 + 16); // needed separately, not cached
				if(below == BAN_SOLID || below == BAN_ICE || jump_right == BAN_SOLID || jump_right == BAN_ICE){
					player[c1].y_add = -280000L;
					player[c1].anim = 2;
					player[c1].frame = 0;
					player[c1].frame_tick = 0;
					player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
					player[c1].state &= ~STATE_JUMP_READY;
					player[c1].state |= STATE_JUMP_ABORT;
					TriggerFx((cheats & CHEAT_POGOSTICK)?SFX_SPRING:SFX_JUMP, 255, 1);
				}
				if(GET_BAN_MAP_IN_WATER(s1, s2)){
					player[c1].y_add = -196608L;
					player[c1].state &= ~(STATE_IN_WATER|STATE_JUMP_READY);
					player[c1].anim = 2;
					player[c1].frame = 0;
					player[c1].frame_tick = 0;
					player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
					player[c1].state |= STATE_JUMP_ABORT;
					TriggerFx((cheats & CHEAT_POGOSTICK)?SFX_SPRING:SFX_JUMP, 255, 1);
				}
			}
			if(!(cheats & CHEAT_POGOSTICK) && !(player[c1].state & STATE_UP)){
				player[c1].state |= STATE_JUMP_READY;
				if((player[c1].state & STATE_IN_WATER) && player[c1].y_add < 0 && (player[c1].state & STATE_JUMP_ABORT)){
					player[c1].y_add += (cheats & CHEAT_GRAVITY) ? 16384 : 32768;
					if(player[c1].y_add > 0)
						player[c1].y_add = 0;
				}
			}
		}else{
			if(player[c1].state & STATE_UP){
				player[c1].y_add -= 16384;
				if(player[c1].y_add < -400000L)
					player[c1].y_add = -400000L;
				if(GET_BAN_MAP_IN_WATER(s1, s2))
					player[c1].state &= ~STATE_IN_WATER;
				u16 r2 = frame_rnd + (c1 * 73);
				if((r2 & 127) < 50){
					add_object(OBJ_SMOKE,
						(player[c1].x >> 16) + 6 + ((r2 >> 13) & 3),
						(player[c1].y >> 16) + 10 + ((r2 >> 15) & 3),
						0,
						16384 + ((r2 >> 7) & 8191),
						OBJ_ANIM_SMOKE, 0);
				}
			}
		}

		player[c1].x += player[c1].x_add;
		if((player[c1].x >> 16) < 0){
			player[c1].x = 0;
			player[c1].x_add = 0;
		}
		if((player[c1].x >> 16) + 15 > 351){
			player[c1].x = 336L << 16;
			player[c1].x_add = 0;
		}

		player[c1].y += player[c1].y_add;

		player[c1].frame_tick++;
		if(player[c1].frame_tick >= player_anims[player[c1].anim].frame[player[c1].frame].ticks){
			player[c1].frame++;
			if(player[c1].frame >= player_anims[player[c1].anim].num_frames){
				if(player[c1].anim != 6)
					player[c1].frame = player_anims[player[c1].anim].restart_frame;
				else
					position_player(c1);
			}
			player[c1].frame_tick = 0;
		}
		player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
	}
}

void position_player(u8 player_num){
	u8 c1;

	while(1){
		while(1){
			u8 s1 = (GetPrngNumber(0)%22);
			u8 s2 = (GetPrngNumber(0)%16);
			if(ban_map[s2][s1] == BAN_VOID && (ban_map[s2 + 1][s1] == BAN_SOLID || ban_map[s2 + 1][s1] == BAN_ICE))
				break;
		}
		for(c1 = 0; c1 < MAX_PLAYERS; c1++){
			if(c1 != player_num && (player_enabled&(1<<c1))){
				if(abs((s1 << 4) - (player[c1].x >> 16)) < 32 && abs((s2 << 4) - (player[c1].y >> 16)) < 32)
					break;
			}
		}
		if(c1 == MAX_PLAYERS){
			player[player_num].x = (long) s1 << 20;
			player[player_num].y = (long) s2 << 20;
			player[player_num].x_add = player[player_num].y_add = 0;
			player[player_num].state &= ~STATE_DIR;
			player[player_num].state |= STATE_JUMP_READY;
			player[player_num].state &= ~STATE_IN_WATER;
			player[player_num].anim = 0;
			player[player_num].frame = 0;
			player[player_num].frame_tick = 0;
			////player[player_num].image = player_anims[player[player_num].anim].frame[player[player_num].frame].image;

			if(is_server){
				if(is_net)
					serverSendAlive(player_num);
				player[player_num].state &= ~STATE_DEAD;
			}

			break;
		}
	}

}


static void add_object(u8 type, u32 x, u32 y, u32 x_add, u32 y_add, u8 anim, u8 frame){
	for(u8 c1 = 0; c1 < MAX_OBJECTS; c1++){
		if(objects[c1].used == 0){
			objects[c1].used = 1;
			objects[c1].type = type;
			objects[c1].x = (long) x << 16;
			objects[c1].y = (long) y << 16;
			objects[c1].x_add = x_add;
			objects[c1].y_add = y_add;
			objects[c1].x_acc = 0;
			objects[c1].y_acc = 0;
			objects[c1].anim = anim;
			objects[c1].frame = frame;
			objects[c1].ticks = object_anims[anim].frame[frame].ticks;
			objects[c1].image = object_anims[anim].frame[frame].image;
			break;
		}
	}
}


static void update_objects(){
	////u8 s1 = 0;

	for(u8 c1 = 0; c1 < MAX_OBJECTS; c1++){
		if(!(objects[c1].used == 1))
			continue;

		switch (objects[c1].type){
		case OBJ_SPRING:
			objects[c1].ticks--;
			if(objects[c1].ticks <= 0){
				objects[c1].frame++;
				if(objects[c1].frame >= object_anims[objects[c1].anim].num_frames){
					objects[c1].frame--;
					objects[c1].ticks = object_anims[objects[c1].anim].frame[objects[c1].frame].ticks;
				}else{
					objects[c1].ticks = object_anims[objects[c1].anim].frame[objects[c1].frame].ticks;
					objects[c1].image = object_anims[objects[c1].anim].frame[objects[c1].frame].image;
				}
			}
			if(objects[c1].used == 1)
				add_pob(main_info.draw_page, objects[c1].x >> 16, objects[c1].y >> 16, objects[c1].image, &object_gobs);
			break;
		case OBJ_SPLASH:
			objects[c1].ticks--;
			if(objects[c1].ticks <= 0){
				objects[c1].frame++;
				if(objects[c1].frame >= object_anims[objects[c1].anim].num_frames)
					objects[c1].used = 0;
				else{
					objects[c1].ticks = object_anims[objects[c1].anim].frame[objects[c1].frame].ticks;
					objects[c1].image = object_anims[objects[c1].anim].frame[objects[c1].frame].image;
				}
			}
			if(objects[c1].used == 1)
				add_pob(main_info.draw_page, objects[c1].x >> 16, objects[c1].y >> 16, objects[c1].image, &object_gobs);
			break;
		case OBJ_SMOKE:
			objects[c1].x += objects[c1].x_add;
			objects[c1].y += objects[c1].y_add;
			objects[c1].ticks--;
			if(objects[c1].ticks <= 0){
				objects[c1].frame++;
				if(objects[c1].frame >= object_anims[objects[c1].anim].num_frames)
					objects[c1].used = 0;
				else{
					objects[c1].ticks = object_anims[objects[c1].anim].frame[objects[c1].frame].ticks;
					objects[c1].image = object_anims[objects[c1].anim].frame[objects[c1].frame].image;
				}
			}
			if(objects[c1].used == 1)
				add_pob(main_info.draw_page, objects[c1].x >> 16, objects[c1].y >> 16, objects[c1].image, &object_gobs);
			break;
		case OBJ_YEL_BUTFLY:
		case OBJ_PINK_BUTFLY:
			objects[c1].x_acc += (GetPrngNumber(0)%128) - 64;
			if(objects[c1].x_acc < -1024)
				objects[c1].x_acc = -1024;
			if(objects[c1].x_acc > 1024)
				objects[c1].x_acc = 1024;
			objects[c1].x_add += objects[c1].x_acc;
			if(objects[c1].x_add < -32768)
				objects[c1].x_add = -32768;
			if(objects[c1].x_add > 32768)
				objects[c1].x_add = 32768;
			objects[c1].x += objects[c1].x_add;
			if((objects[c1].x >> 16) < 16){
				objects[c1].x = 16 << 16;
				objects[c1].x_add = -objects[c1].x_add >> 2;
				objects[c1].x_acc = 0;
			}else if((objects[c1].x >> 16) > 350){
				objects[c1].x = 350 << 16;
				objects[c1].x_add = -objects[c1].x_add >> 2;
				objects[c1].x_acc = 0;
			}
			if(ban_map[objects[c1].y >> 20][objects[c1].x >> 20] != 0){
				if(objects[c1].x_add < 0){
					objects[c1].x = (((objects[c1].x >> 16) + 16) & 0xfff0) << 16;
				}else{
					objects[c1].x = ((((objects[c1].x >> 16) - 16) & 0xfff0) + 15) << 16;
				}
				objects[c1].x_add = -objects[c1].x_add >> 2;
				objects[c1].x_acc = 0;
			}
			objects[c1].y_acc += (GetPrngNumber(0)%64) - 32;
			if(objects[c1].y_acc < -1024)
				objects[c1].y_acc = -1024;
			if(objects[c1].y_acc > 1024)
				objects[c1].y_acc = 1024;
			objects[c1].y_add += objects[c1].y_acc;
			if(objects[c1].y_add < -32768)
				objects[c1].y_add = -32768;
			if(objects[c1].y_add > 32768)
				objects[c1].y_add = 32768;
			objects[c1].y += objects[c1].y_add;
			if((objects[c1].y >> 16) < 0){
				objects[c1].y = 0;
				objects[c1].y_add = -objects[c1].y_add >> 2;
				objects[c1].y_acc = 0;
			}else if((objects[c1].y >> 16) > 255){
				objects[c1].y = 255 << 16;
				objects[c1].y_add = -objects[c1].y_add >> 2;
				objects[c1].y_acc = 0;
			}
			if(ban_map[objects[c1].y >> 20][objects[c1].x >> 20] != 0){
				if(objects[c1].y_add < 0){
					objects[c1].y = (((objects[c1].y >> 16) + 16) & 0xfff0) << 16;
				}else{
					objects[c1].y = ((((objects[c1].y >> 16) - 16) & 0xfff0) + 15) << 16;
				}
				objects[c1].y_add = -objects[c1].y_add >> 2;
				objects[c1].y_acc = 0;
			}
			if(objects[c1].type == OBJ_YEL_BUTFLY){
				if(objects[c1].x_add < 0 && objects[c1].anim != OBJ_ANIM_YEL_BUTFLY_LEFT){
					objects[c1].anim = OBJ_ANIM_YEL_BUTFLY_LEFT;
					objects[c1].frame = 0;
					objects[c1].ticks = object_anims[objects[c1].anim].frame[objects[c1].frame].ticks;
					objects[c1].image = object_anims[objects[c1].anim].frame[objects[c1].frame].image;
				}else if(objects[c1].x_add > 0 && objects[c1].anim != OBJ_ANIM_YEL_BUTFLY_RIGHT){
					objects[c1].anim = OBJ_ANIM_YEL_BUTFLY_RIGHT;
					objects[c1].frame = 0;
					objects[c1].ticks = object_anims[objects[c1].anim].frame[objects[c1].frame].ticks;
					objects[c1].image = object_anims[objects[c1].anim].frame[objects[c1].frame].image;
				}
			}else{
				if(objects[c1].x_add < 0 && objects[c1].anim != OBJ_ANIM_PINK_BUTFLY_LEFT){
					objects[c1].anim = OBJ_ANIM_PINK_BUTFLY_LEFT;
					objects[c1].frame = 0;
					objects[c1].ticks = object_anims[objects[c1].anim].frame[objects[c1].frame].ticks;
					objects[c1].image = object_anims[objects[c1].anim].frame[objects[c1].frame].image;
				}else if(objects[c1].x_add > 0 && objects[c1].anim != OBJ_ANIM_PINK_BUTFLY_RIGHT){
					objects[c1].anim = OBJ_ANIM_PINK_BUTFLY_RIGHT;
					objects[c1].frame = 0;
					objects[c1].ticks = object_anims[objects[c1].anim].frame[objects[c1].frame].ticks;
					objects[c1].image = object_anims[objects[c1].anim].frame[objects[c1].frame].image;
				}
			}
			objects[c1].ticks--;
			if(objects[c1].ticks <= 0){
				objects[c1].frame++;
				if(objects[c1].frame >= object_anims[objects[c1].anim].num_frames)
					objects[c1].frame = object_anims[objects[c1].anim].restart_frame;
				else{
					objects[c1].ticks = object_anims[objects[c1].anim].frame[objects[c1].frame].ticks;
					objects[c1].image = object_anims[objects[c1].anim].frame[objects[c1].frame].image;
				}
			}
			if(objects[c1].used == 1)
				add_pob(main_info.draw_page, objects[c1].x >> 16, objects[c1].y >> 16, objects[c1].image, &object_gobs);
			break;
		}
	}
}


u8 init_level(u8 level, char *pal){

	for(u8 c1 = 0; c1 < MAX_PLAYERS; c1++){
		if((player_enabled&(1<<c1))){
			player[c1].bumps = 0;
			for(u8 c2 = 0; c2 < MAX_PLAYERS; c2++)
				player[c1].bumped[c2] = 0;
			position_player(c1);

		}
	}

	for(u8 c1 = 0; c1 < MAX_OBJECTS; c1++)
		objects[c1].used = 0;

	for(u8 c1 = 0; c1 < 16; c1++){
		for(u8 c2 = 0; c2 < 22; c2++){
			if(ban_map[c1][c2] == BAN_SPRING)
				add_object(OBJ_SPRING, c2 << 4, c1 << 4, 0, 0, OBJ_ANIM_SPRING, 5);
		}
	}

	for(u8 i = 0; i < 2; i++){
		while(1){
			u8 s1 = (GetPrngNumber(0)%22);
			u8 s2 = (GetPrngNumber(0)%16);
			if(ban_map[s2][s1] == BAN_VOID){
				add_object(i?OBJ_PINK_BUTFLY:OBJ_YEL_BUTFLY, (s1 << 4) + 8, (s2 << 4) + 8, ((GetPrngNumber(0)%65535) - 32768) * 2, ((GetPrngNumber(0)%65535) - 32768) * 2, 0, 0);
				break;
			}
		}
	}

	return 0;
}