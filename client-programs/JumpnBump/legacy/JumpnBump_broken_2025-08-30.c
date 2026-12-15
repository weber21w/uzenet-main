/*
 * Copyright (C) 1998 Brainchild Design - http://brainchilddesign.com/
 * Copyright (C) 2001 Chuck Mason <cemason@users.sourceforge.net>
 * Copyright (C) 2002 Florian Schulze <crow@icculus.org>
 * Copyright (C) 2015 Côme Chilliet <come@chilliet.eu>
 *
 * Uzebox port by D3thAdd3r(Lee Weber) 2025
 *
 * This file is part of Jump 'n Bump.
 *
 * Jump 'n Bump is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "JumpnBump.h"

static void setup_logo(){

}

static void animate_logo(){

}

static inline u8 lfsr_rand8(){
	lfsr_state = (lfsr_state >> 1) ^ (-(lfsr_state & 1u) & 0xB400u);
	return (u8)(lfsr_state >> 8);
}

static void kill_player(u8 c1, u8 c2){
	if(player[c1].y_add >= 0){
		if((game_state & GS_IS_SERVER))
			serverSendKillPacket(c1, c2);
	}else if(player[c2].y_add < 0)
		player[c2].y_add = 0;
	}
}

static void collision_check(){
	for(u8 c1 = 0; c1 < MAX_PLAYERS; c1++){
		if(!(player_enabled & (1<<c1)))
			continue;

		player_t *p1 = &player[c1];
		if(p1->state & STATE_DEAD)
			continue;

		s32 x1 = p1->x >> 16;
		s32 y1 = p1->y >> 16;

		u8 row = (y1 + 16) >> 4;//prefetch player1 ground tiles
		u8 below_mid = 0;
		if(row < 17){
			u8 col_mid = (x1 + 8) >> 4;
			below_mid = BAN_PX((s16)(x1 + 8), (s16)(y1 + 16));
		}

		for(u8 c2 = c1 + 1; c2 < MAX_PLAYERS; c2++){
			if(!(player_enabled & (1<<c2)))
				continue;

			player_t *p2 = &player[c2];
			if(p2->state & STATE_DEAD)
				continue;

			s32 x2 = p2->x >> 16;
			s32 y2 = p2->y >> 16;

			s16 dx = x1 - x2;//compute horizontal & vertical deltas once
			if(dx < 0)
				dx = -dx;
			if(dx >= 14)//no overlap
				continue;

			s16 dy = y1 - y2;
			if(dy < 0)
				dy = -dy;
			if(dy >= 20)
				continue;

			if(dx < 14 && dy < 20){//both overlap horizontally and vertically?
				if(y1 < y2){//bounce if hitting from above
					if(!(p1->state & STATE_DEAD)){
						p1->y_add = STOMP_BOUNCE_UP;
						p1->state |= STATE_JUMP_ABORT;
					}
					if(!(p2->state & STATE_DEAD)){
						kill_player(c2);
					}
				}else{
					if(!(p2->state & STATE_DEAD)){
						p2->y_add = STOMP_BOUNCE_UP;
						p2->state |= STATE_JUMP_ABORT;
					}
					if(!(p1->state & STATE_DEAD)){
						kill_player(c1);
					}
				}
			}
		}

		if(below_mid == BAN_SOLID || below_mid == BAN_SPRING){//player vs environment collision
			if(p1->y_add > 0){
				p1->y_add = 0;
				p1->y = (y1 & ~15) << 16;//snap to tile boundary
			}
		}
	}
}


static void init(){
	ClearVram();
	FadeOut(1,0);
	lfsr_state = GetTrueRandomSeed();
	if(lfsr_state == 0)
		lfsr_state = 0xACE;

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
		if(detected_ram < JNB_MIN_RAM){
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
		Print(3,VRAM_TILES_H-3,PSTR("ERROR: FILE NOT FOUND"));
		Print(3,VRAM_TILES_H-1,PSTR("WAS ROM RENAMED?"));
		goto INIT_FAIL;
	}

	return;

INIT_FAIL:
	WaitVsync(240);
INIT_FAIL_NO_WAIT:
	SoftReset();
	return 0;
}


void intermission_screen(){

}


int main(){
	init();

#if (SERVER_BUILD == 0)
GAME_START:
	game_state = GS_SOUND_FADE_IN;
	SetMasterVolume(0);
	StartSong(mus_bump);
	FadeIn(3,0);
#endif

GAME_LOOP:
	
	if(players_enabled == 0){//(key_pressed(1) == 1)){
		if((game_state & GS_NET_GAME)){
			if((game_state & GS_IS_SERVER))
				serverTellEveryoneGoodbye();
			else
				tellServerGoodbye();
			
		}
		game_state |= GS_ROUND_END;
		game_state &= ~GS_SOUND_FADE_IN;
	}

	if((game_state & GS_NET_GAME)){
		if((game_state & GS_IS_SERVER))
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

	if((game_state & GS_NET_GAME)){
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
	intermission_screen();
	goto GAME_START;
}


static void player_x_move(u8 c1, s8 dir){
    s16 s1 = (player[c1].x >> 16);
    s16 s2 = (player[c1].y >> 16);

    u8 below_left	= BM(s1,      s2 + 16);
    u8 below		= BM(s1 + 8,  s2 + 16);
    u8 below_right	= BM(s1 + 15, s2 + 16);

    if(below == BAN_ICE){//handle ice movement
        if((dir < 0 && player[c1].x_add > 0) || (dir > 0 && player[c1].x_add < 0))
            player[c1].x_add += (s32)dir * X_ACCEL_ICE_FAST;
        else
            player[c1].x_add += (s32)dir * X_ACCEL_ICE_SLOW;
    }else if((below_left != BAN_SOLID && below_right == BAN_ICE) || (below_left == BAN_ICE && below_right != BAN_SOLID)){//also on ice
        if((dir < 0 && player[c1].x_add > 0) || (dir > 0 && player[c1].x_add < 0))
            player[c1].x_add += (s32)dir * X_ACCEL_ICE_FAST;
        else
            player[c1].x_add += (s32)dir * X_ACCEL_ICE_SLOW;

    }else{//normal ground movement
        if((dir < 0 && player[c1].x_add > 0) || (dir > 0 && player[c1].x_add < 0)){//brake if opposing intended direction
            player[c1].x_add += (s32)dir * 16384;

            if(!(player[c1].state & STATE_IN_WATER) && below == BAN_SOLID){//kick up dust when braking
                add_object(OBJ_SMOKE,
                    (player[c1].x >> 16) + 2 + RAND_RANGE(9),
                    (player[c1].y >> 16) + 13 + RAND_RANGE(5),
                    0,
                    -16384 - RAND_RANGE(8192),
                    OBJ_ANIM_SMOKE, 0);
            }
        }else{//accelerating in same direction
            player[c1].x_add += (s32)dir * X_ACCEL_RUN;
        }
    }

    if(player[c1].x_add < -98304L)//clamp horizontal speed
		player[c1].x_add = -98304L;
    else if(player[c1].x_add >  98304L)
		player[c1].x_add =  98304L;

    if(dir < 0)
	player[c1].state |=  STATE_DIR;
    else
	player[c1].state &= ~STATE_DIR;

    if(player[c1].frame_tick > 250){//start run animation if we were idle
        player[c1].frame = 1;
        player[c1].frame_tick = ANIM_RUN_TICKS;
    }
}

static void steer_players(){
	s32 s1 = 0, s2 = 0;
	u16 frame_rnd = RAND16();

	update_player_actions();

	for(u8 c1 = 0; c1 < MAX_PLAYERS; c1++){
		if(!(player_enabled & (1<<c1)))
			continue;
#if (SERVER_BUILD == 0)
		if(!(game_state & GS_NET_GAME) && (bot_enabled & (1<<c1))){
#else
		if((bot_enabled & (1<<c1))){
#endif
			if(pgm_read_byte(&bot_rr_table[c1]) == rr_frame)//pre-computed round-robin scheduling
				bot_update(c1);
		}

		if(player[c1].state & STATE_DEAD)
			continue;

		s1 = player[c1].x >> 16;
		s2 = player[c1].y >> 16;

		u8 below_left, below, below_right;//prefetch three ground tiles once per player
		u8 row = (s2 + 16) >> 4;
		if(row >= 17){//22){
			below_left = below = below_right = BAN_VOID;
		}else{
			u8 col = s1 >> 4;
			u8 col_mid = (s1 + 8) >> 4;
			u8 col_right = (s1 + 15) >> 4;
			below_left  = BAN_RC((u8)row, (u8)(s1 >> 4));
			below       = BAN_RC((u8)row, (u8)((s1 + 8) >> 4));
			below_right = BAN_RC((u8)row, (u8)((s1 + 15) >> 4));

		}

		if((player[c1].state & STATE_LEFT) && (player[c1].state & STATE_RIGHT)){
			if(!(player[c1].state & STATE_DIR)){
				player[c1].state ^= STATE_LEFT;
			}else{
				player[c1].state ^= STATE_RIGHT;
			}
		}

		if(player[c1].state & STATE_LEFT){
			player_x_move(c1, -1);
		}else if(player[c1].state & STATE_RIGHT){
			player_x_move(c1, +1);
		}else{//stopping
			if(below == BAN_SOLID || below == BAN_SPRING ||
			  (((below_left == BAN_SOLID || below_left == BAN_SPRING) && below_right != BAN_ICE) ||
			  (below_left != BAN_ICE && (below_right == BAN_SOLID || below_right == BAN_SPRING)))){
				if(player[c1].x_add < 0){
					player[c1].x_add += X_ACCEL_BRAKE;
					if(player[c1].x_add > 0)
						player[c1].x_add = 0;
				}else if(player[c1].x_add > 0){
					player[c1].x_add -= X_ACCEL_BRAKE;
					if(player[c1].x_add < 0)
						player[c1].x_add = 0;
				}
				if(player[c1].x_add && below == BAN_SOLID){
					u16 r = frame_rnd + (c1 * 37);
					add_object(OBJ_SMOKE,
						(player[c1].x >> 16) + 2 + (r & 7),
						(player[c1].y >> 16) + 13 + ((r >> 3) & 3),
						0,
						-X_ACCEL_BRAKE - ((r >> 5) & 8191),
						OBJ_ANIM_SMOKE, 0);
				}
			}
			player[c1].frame = 0;
			player[c1].frame_tick = 255;//so player_x_move can know if it's the first running tick
		}

		if(!(cheats & CHEAT_JETPACK)){
			if((cheats & CHEAT_POGOSTICK) || ((player[c1].state & STATE_JUMP_READY) && (player[c1].state & STATE_UP))){
				if(s2 < -16) s2 = -16;

				u8 jump_right = MAP_TILE(s1 + 15, s2 + 16); //need separately, not cached
				if(below == BAN_SOLID || below == BAN_ICE || jump_right == BAN_SOLID || jump_right == BAN_ICE){
					player[c1].y_add = JUMP_GROUND;
					player[c1].frame = 0;
					player[c1].frame_tick = 0;
					player[c1].image = player_anims[player[c1].anim].frame[player[c1].frame].image + (player[c1].state & STATE_DIR) * 9;
					player[c1].state &= ~STATE_JUMP_READY;
					player[c1].state |= STATE_JUMP_ABORT;
					TriggerFx((cheats & CHEAT_POGOSTICK)?SFX_SPRING:SFX_JUMP, 255, 1);
				}
				if(GET_BAN_MAP_IN_WATER(s1, s2)){
					player[c1].y_add = JUMP_WATER;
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
		}else{//jetpack
			if(player[c1].state & STATE_UP){
				player[c1].y_add -= 16384;
				if(player[c1].y_add < JETPACK_MAX_UP)
					player[c1].y_add = JETPACK_MAX_UP;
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
/*
//TODO, we shoud be able to eliminate these checks with a properly enclosed map..
		if((player[c1].x >> 16) < 0){
			player[c1].x = 0;
			player[c1].x_add = 0;
		}else if((player[c1].x >> 16) + 15 > 351){
			player[c1].x = 336L << 16;
			player[c1].x_add = 0;
		}
*/
		player[c1].y += player[c1].y_add;

		if(++player[c1].frame_tick >= player_anims[player[c1].anim].frame[player[c1].frame].ticks){
			if(++player[c1].frame >= player_anims[player[c1].anim].num_frames){
				if(player[c1].anim != 6)
					player[c1].frame = player_anims[player[c1].anim].restart_frame;
				else
					position_player(c1);
			}
			player[c1].frame_tick = 0;
		}
	}
	if(++rr_frame >= BOT_FRAME_SKIP + 1)
		rr_frame = 0;
}

static void position_player(u8 p){
	u8 c1;

	while(1){
		while(1){
			u8 s1 = RAND_RANGE(22);
			u8 s2 = RAND_RANGE(16);
			if(BAN_RC(s2, s1) == BAN_VOID && (BAN_RC((u8)(s2+1), s1) == BAN_SOLID || BAN_RC((u8)(s2+1), s1) == BAN_ICE) )
				break;
		}
		for(c1 = 0; c1 < MAX_PLAYERS; c1++){
			if(c1 != p && (player_enabled&(1<<c1))){
				if(abs((s1 << 4) - (player[c1].x >> 16)) < 32 && abs((s2 << 4) - (player[c1].y >> 16)) < 32)
					break;
			}
		}
		if(c1 == MAX_PLAYERS){
			player[p].x = (s32) s1 << 20;
			player[p].y = (s32) s2 << 20;
			player[p].x_add = player[p].y_add = 0;
			player[p].state = STATE_JUMP_READY;
			player[p].frame = 0;
			player[p].frame_tick = 0;

			if((game_state & GS_IS_SERVER)){
				if((game_state & GS_NET_GAME))
					serverSendAlive(p);
				player[p].state &= ~STATE_DEAD;
			}

			break;
		}
	}

}


static void add_object(u8 type, u32 x, u32 y, u32 x_add, u32 y_add, u8 anim, u8 frame){
	for(u8 c1 = 0; c1 < MAX_OBJECTS; c1++){
		if(!(objects[c1].state & OSTATE_USED)){
			objects[c1].state = OSTATE_USED;
			objects[c1].type = type;
			objects[c1].x = (s32) x << 16;
			objects[c1].y = (s32) y << 16;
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
	u16 frame_rnd = RAND16();
	for(u8 c1 = 0; c1 < MAX_OBJECTS; c1++){
		if(!(objects[c1].state & OSTATE_USED))
			continue;

		object[c1].ticks--;
		switch(objects[c1].type){
			case OBJ_SPRING:
				if(objects[c1].state == OSTATE_READY)//not activated?
					continue;
				if(objects[c1].ticks == 0){
					objects[c1].ticks = 3;
					if(++objects[c1].frame > 4){//finished?
						objects[c1].state = OSTATE_READY;
					}
				}
				u8 t;
				if(objects[c1].frame < 3)
					t = FIRST_SPRING_FRAME+objects[c1].frame;
				else
					t = FIRST_SPRING_FRAME+2-(objects[c1].frame-3);
				break;

			case OBJ_SPLASH:
				if(objects[c1].ticks == 0){
					objects[c1].ticks = 2;
					if(++objects[c1].frame > 8){
						objects[c1].state = OSTATE_UNUSED;
						break;
					}
				}
				u8 t = FIRST_SPLASH_FRAME+f;
				//draw sprite frame
				break;

			case OBJ_SMOKE:
				if(objects[c1].ticks == 0){
					if(++objects[c1].frame > 5){
						objects[c1].state = OSTATE_UNUSED;
					}else{
						objects[c1].ticks = 2;
						objects[c1].x += objects[c1].x_add;
						objects[c1].y += objects[c1].y_add;
					}
				}
				u8 t = FIRST_SMOKE_SPRITE+objects[c1].frame;
				//draw sprite
				break;

			case OBJ_YEL_BUTFLY:
			case OBJ_PINK_BUTFLY:
				objects[c1].x_acc += (RAND_RANGE(128)) - 64;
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
				if(BAN_RC((u8)(objects[c1].y >> 20), (u8)(objects[c1].x >> 20)) != BAN_VOID){
					if(objects[c1].x_add < 0){
						objects[c1].x = (((objects[c1].x >> 16) + 16) & 0xfff0) << 16;
					}else{
						objects[c1].x = ((((objects[c1].x >> 16) - 16) & 0xfff0) + 15) << 16;
					}
					objects[c1].x_add = -objects[c1].x_add >> 2;
					objects[c1].x_acc = 0;
				}
				objects[c1].y_acc += RAND_RANGE(64) - 32;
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
				if(objects[c1].x_add < 0 && !(objects[c1].state & OSTATE_LEFT)){
					objects[c1].state |= OSTATE_LEFT;
				}else if(objects[c1].x_add > 0 && (objects[c1].state & OSTATE_LEFT){
					objects[c1].state ^= OSTATE_LEFT;
				}
				if(objects[c1].ticks == 0){
					objects[c1].ticks = 2;
					if(++objects[c1].frame > 9){
						objects[c1].frame = 0;
					}
				}
				u8 t = objects[c1].frame+FIRST_BUTTERFLY_SPRITE;
				t += (objects[c1].type == TYPE_YEL_BUTTERFLY) ? 0 : 6;
				u8 f = (objects[c1].state & OSTATE_LEFT) ? SPRITE_FLIP_X : 0;
				//draw sprite with flags
				break;
		}
	}
}


static u8 init_level(u8 level){
	for(u8 c1 = 0; c1 < MAX_PLAYERS; c1++){
		if((player_enabled&(1<<c1))){
			player[c1].bumps = 0;
			for(u8 c2 = 0; c2 < MAX_PLAYERS; c2++)
				player[c1].bumped[c2] = 0;
#if (SERVER_BUILD == 0)
			if(!(game_state & GS_NET_GAME))
#endif
				position_player(c1);
		}
	}

	for(u8 c1 = 0; c1 < MAX_OBJECTS; c1++)
		objects[c1].state = OSTATE_UNUSED;

	for(u8 c1 = 0; c1 < 16; c1++){
		for(u8 c2 = 0; c2 < 22; c2++){
			if(ban_map[c1][c2] == BAN_SPRING)
				add_object(OBJ_SPRING, c2 << 4, c1 << 4, 0, 0, OBJ_ANIM_SPRING, 5);
		}
	}

	for(u8 i = 0; i < 2; i++){
		while(1){
			u8 s1 = RAND_RANGE(22);
			u8 s2 = RAND_RANGE(16);
			if(ban_map[s2][s1] == BAN_VOID){
				s16 vx = (s16)RAND16() - 32768;
				s16 vy = (s16)RAND16() - 32768;
				add_object(i?OBJ_PINK_BUTFLY:OBJ_YEL_BUTFLY, (s1 << 4) + 8, (s2 << 4) + 8, ((s32)vx) * 2, ((s32)vy) * 2, 0, 0);
				break;
			}
		}
	}

	return 0;
}


static inline u8 bot_get_delay(const bot_profile_t *p){
	u8 min = BOT_READ_BYTE(p->delay_min);
	u8 max = BOT_READ_BYTE(p->delay_max);
	return (u8)(min + (RAND8() % (u8)(max - min + 1)));
}
	
static inline u8 bot_next_waypoint(const waypoint_t *wp){
	u8 count = BOT_READ_BYTE(wp->branch_count);
	if(count == 1) return BOT_READ_BYTE(wp->next_wps[0]);

	u8 r = RAND8(), acc = 0;
	for(u8 i = 0; i < count; i++){
		acc += BOT_READ_BYTE(wp->weights[i]);
		if(r < acc) return BOT_READ_BYTE(wp->next_wps[i]);
	}
	return BOT_READ_BYTE(wp->next_wps[count - 1]);
}

static void bot_init(){
	for(u8 i = 0; i < MAX_PLAYERS; i++){
		if(bot_enabled & (1<<i))
			bot_reset(i);
	}
}

static void bot_reset(u8 idx){
	bot_state_t *b = &bots[idx];
	b->personality = (u8)(idx % (sizeof(bot_profiles)/sizeof(bot_profiles[0])));
	b->fighting = 0;
	b->stuck = 0;
	b->delay = 0;
	b->current_wp = (u8)(idx % MAX_WAYPOINTS);
	b->target_wp = b->current_wp;
	b->stuck_timer = 0;
	player[idx].pad = 0;
}

static void bot_update(u8 idx){
	bot_state_t *b = &bots[idx];
	player_t *p = &player[idx];
	const bot_profile_t *prof = &bot_profiles[b->personality];

	if(b->delay){
		b->delay--;
		return;
	}

	p->pad = 0;

	u8 my_team = GET_TEAM(idx);
	u8 target_idx = 0xFF;
	u16 best_dist = 0xFFFF;
	s16 best_dx = 0, best_dy = 0;

	s16 px = (s16)(p->x >> 16);
	s16 py = (s16)(p->y >> 16);

	for(u8 j=0; j<MAX_PLAYERS; j++){
		if(j == idx || !(player_enabled & (1<<j)) || GET_TEAM(j) == my_team)
		continue;

		s16 qx = (s16)(player[j].x >> 16);
		s16 qy = (s16)(player[j].y >> 16);
		s16 dx = qx - px, dy = qy - py;
		u16 taxi = (u16)(ABS16(dx) + ABS16(dy));
		if(taxi < best_dist){
			best_dist = taxi; best_dx = dx; best_dy = dy; target_idx = j;
		}
	}

	if(target_idx != 0xFF && best_dist <= BOT_FIGHT_TAXI){
		b->fighting = 1;
		if(best_dx < -2){
			p->pad |= BTN_LEFT;
		}else if(best_dx > 2){
			p->pad |= BTN_RIGHT;
		}
		if(best_dy < -16 && RAND8() < BOT_READ_BYTE(prof->jumpiness))
			p->pad |= BTN_UP;
		b->delay = bot_get_delay(prof);
		return;
	}
	b->fighting = 0;

	const waypoint_t *wp = &waypoints[b->target_wp];
	s16 tx = (s16)pgm_read_word(&wp->x);
	s16 ty = (s16)pgm_read_word(&wp->y);
	s16 wx = tx - px, wy = ty - py;

	if(wx < -1){
		p->pad |= BTN_LEFT;
	}else if(wx > 1){
		p->pad |= BTN_RIGHT;
	}

	if(wy < -16 && RAND8() < BOT_READ_BYTE(prof->jumpiness))
		p->pad |= BTN_UP;

	if((u16)(wx*wx + wy*wy) < 64){
		b->current_wp = b->target_wp;
		b->target_wp = bot_next_waypoint(wp);
	}

	b->delay = bot_get_delay(prof);
}