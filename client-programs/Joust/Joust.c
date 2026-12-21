#include "Joust.h"

static void DrawLives(u8 p){
	u8 t;
	if(!p || p > 1){
		t = lives[0];
		if(t > 9)
			t = 9;
		PrintChar(LIVES_X_P1,LIVES_Y,'0'+t);
	}
	if(p){
		t = lives[1];
		if(t > 9)
			t = 9;
		PrintChar(LIVES_X_P2,LIVES_Y,'0'+t);
	}
}

static void DrawScore(u8 p){
	if(!p || p > 1)
		PrintInt(SCORE_X_P1,SCORE_Y,score[0],1);
	if(p)
		PrintInt(SCORE_X_P2,SCORE_Y,score[1],1);
}

static void DrawBG(){//called once at the start of each round
	u8 woff = wave%100;
	woff = (woff/10)?17:16;
	PrintByte(woff,7,wave%100,0);
	Print(WAVE_X,WAVE_Y,PSTR("WAVE"));

	u8 wave_relative = wave;
	if(wave_relative > 40){
		wave_relative %= 10;
		wave_relative += 40; 
	}
	wave_action = pgm_read_byte(&wave_actions[wave_relative]);
	wave_action_timer = 0;
	if(!(wave_action & WACTION_PLAT1))
		DrawMap(PLAT1_X,PLAT1_Y,plat1a_map);

	if(!(wave_action & WACTION_PLAT2))
		DrawMap(PLAT2_X,PLAT2_Y,plat2a_map);

	if(!(wave_action & WACTION_PLAT3))
		DrawMap(PLAT3_X,PLAT3_Y,plat3a_map);

	DrawMap(PLAT4_X,PLAT4_Y,plat4a_map);

	if(!(wave_action & WACTION_PLAT5))
		DrawMap(PLAT5_X,PLAT5_Y,plat5a_map);

	DrawMap(PLAT6_X,PLAT6_Y,plat6a_map);
	DrawMap(PLAT7_X,PLAT7_Y,plat7a_map);

	/*for(u8 y=11; y<11+4; y++){
		for(u8 x=4; x<4+10; x++){
			SetTile(x,y,0);
		}
	}*/
	if(wave_action & WACTION_INTRO){//wave 1, full bridge, no lava
		DrawMap(0,SCREEN_TILES_V-2,bridgela_map);
		DrawMap(SCREEN_TILES_H-6,SCREEN_TILES_V-2,bridgera_map);
	}else if(wave_action & WACTION_RAISE_LAVA){//wave 2, raised lava, burn bridge
		DrawMap(0,SCREEN_TILES_V-2,bridgela_map);
		DrawMap(SCREEN_TILES_H-6,SCREEN_TILES_V-2,bridgera_map);
	}else{//no bridge, raised lava(we will immediately overdraw this if the transition type is raise lava...)
		DrawMap(0,SCREEN_TILES_V-2,bridgelf_map);
		DrawMap(SCREEN_TILES_H-6,SCREEN_TILES_V-2,bridgerf_map);
	}
}

static void InitHighScores(){
	struct EepromBlockStruct ebs;
	ebs.id = JOUST_EEPROM_ID;
	for(u8 i=0; i<30; i++)
		ebs.data[i] = pgm_read_byte(&default_eeprom_data[i]);
	EepromWriteBlock(&ebs);
}

static void HighScores(){
	FadeOut(1,1);
	ClearVram();
	SetTileTable(tile_data);
	FadeIn(1,0);
	u32 score = 0;
	struct EepromBlockStruct ebs;
	ebs.id = JOUST_EEPROM_ID;
	if(EepromReadBlock(ebs.id, &ebs)){//doesn't exist?
		Print(10,10,PSTR("EEPROM ERROR"));
		WaitVsync(60);
		goto HIGH_SCORES_END;
	}
	Print((SCREEN_TILES_H/2)-8,3,PSTR("JOUST  CHAMPIONS"));
	for(u8 i=0; i<16; i++){
		u16 voff = ((SCREEN_TILES_H/2)-8)+(3*VRAM_TILES_H)+i;
		u8 t = vram[voff]-RAM_TILES_COUNT;
		if(t){
			vram[voff] = i;
			LoadRamTilesP((i*64),64,tile_data+(t*64));
		}
	}

	for(u8 i=0; i<NUM_HIGH_SCORES; i++){
		PrintByte(8,7+(i*2),i+1,0);
		PrintChar(9,7+(i*2),')');
		for(u8 j=0; j<3; j++){//get and draw initials
			PrintChar(13+j,7+(i*2),ebs.data[(i*6)+j]);
		}
		score = (u32)((u32)(ebs.data[(i*6)+3+0])<<16);//get and draw score
		score |= (u32)((u32)(ebs.data[(i*6)+3+1])<<8);
		score |= (u32)((u32)(ebs.data[(i*6)+3+2])<<0);
		score *= 10;
		PrintInt(23,7+(i*2),score,1);
	}

	u16 ticks = 0;
	while(++ticks < (10*64)){
		WaitVsync(1);
		oldpad[0] = pad[0];
		pad[0] = ReadJoypad(0);
		if(pad[0] && (oldpad[0] != pad[0]))
			break;
		for(u16 i=0; i<16*64; i++){
			if(!ram_tiles[i])
				continue;
			if(ram_tiles[i] < 255)
				ram_tiles[i]++;
			else
				ram_tiles[i] = 1;
		}
	}
HIGH_SCORES_END:
	FadeOut(2,1);
	FadeIn(1,0);
}

static u8 CheckHighscore(u32 score){
	struct EepromBlockStruct ebs;
	ebs.id = JOUST_EEPROM_ID;
	if(EepromReadBlock(ebs.id, &ebs))//doesn't exist?
		return 255;
	for(u8 i=0; i<NUM_HIGH_SCORES; i++){//starting at highest
		u32 t = (u32)((u32)(ebs.data[(i*6)+3+0])<<16);
		t |= (u32)((u32)(ebs.data[(i*6)+3+1])<<8);
		t |= (u32)((u32)(ebs.data[(i*6)+3+2])<<0);
		if(score > t)
			return i;
	}
	return 255;
}

static void AddHighScore(u32 score, u8 *initials){
	u8 s = CheckHighScore(score);
	if(s == 255)//shouldn't happen...
		return;
	struct EepromBlockStruct ebs;
	ebs.id = JOUST_EEPROM_ID;
	if(EepromReadBlock(ebs.id, &ebs))//doesn't exist?
		return;

	for(u8 i=s; i<NUM_HIGH_SCORES-1; i++){//move existing scores downwards
		for(u8 j=0; j<6; j++){
			ebs.data[(i*6)+j+6] = ebs.data[(i*6)+j];
		}
	}

	for(u8 i=0; i<3; i++)
		ebs.data[(s*6)+i] = initials[i];

	ebs.data[(s*6)+3+0] = (u8)((u32)(score>>16)&0xFF);
	ebs.data[(s*6)+3+1] = (u8)((u32)(score>>8)&0xFF);
	ebs.data[(s*6)+3+2] = (u8)((u32)(score>>0)&0xFF);
	EepromWriteBlock(&ebs);
}

static void Score(u8 p, u16 val){
	if(score[p]/POINTS_NEW_BIRD < (score[p]+val)/POINTS_NEW_BIRD)
		lives[p]++;
	score[p] += val;
}

static u8 FindSlot(){
	for(u8 i=0; i<MAX_ACTORS; i++){
		if(actors[i].state == STATE_UNUSED)
			return i;
	}
	return 255;
}

static void SpawnBird(u8 i){//spawn player or enemy by choosing spawn location
	u8 loc = GetPrngNumber(0)%NUM_BIRD_SPAWNS;// Choose spawn location randomly
	actors[i].x = pgm_read_byte(&bird_spawn_points[(loc*2)+0])*32;
	actors[i].y = pgm_read_byte(&bird_spawn_points[(loc*2)+1])*32;
	actors[i].xv = 0;
	actors[i].yv = 0;
	actors[i].state = STATE_RESPAWN;//invulnerable when it first spawns
	actors[i].frame = 0;//reset animation, as we use this to animate the spawning
}

static void BounceX(u8 i){//only while walking, while flying an x collision is full stop
	s32 tmp = (s32)actors[i].xv * BOUNCE_NUMER;
	tmp /= BOUNCE_DENOM;
	actors[i].xv = (s16)tmp;
}

static void BounceY(u8 i){
	s32 tmp = (s32)actors[i].yv * BOUNCE_NUMER;
	tmp /= BOUNCE_DENOM;
	actors[i].yv = (s16)tmp;
}

static void SpawnEggBird(u8 i){
	if(actors[i].type < TYPE_SHADOW_LORD)
		actors[i].type = TYPE_EGG_HUNTER+(TYPE_SHADOW_LORD-actors[i].type);//egg is of an enemy 1 level more difficult...
	else
		actors[i].type = TYPE_EGG_SHADOW_LORD;

	actors[i].state = STATE_EGG_FALL;//this state until landed, when the timer starts
	actors[i].frame = actors[i].ftime = 0;
	actors[i].xv *= 2;
	actors[i].yv *= 2;
}

static void SpawnEggPlat(){//spawn egg by choosing spawn location
	u8 i = FindSlot();
	if(i == 255)
		return;
	u8 loc = GetPrngNumber(0)%NUM_EGG_SPAWNS;
	actors[i].x = pgm_read_byte(&egg_spawn_points[(loc*2)+0])<<FRAC_BITS;
	actors[i].y = pgm_read_byte(&egg_spawn_points[(loc*2)+1])<<FRAC_BITS;
	actors[i].xv = 0;
	actors[i].yv = 0;
	actors[i].state = STATE_RESPAWN;//invulnerable when it first spawns
	actors[i].frame = 0;//reset animation, as we use this to animate the spawning
}

static u8 ClosestEnemy(u8 i){//this x only approach should match original behavior
	u8 t = actors[i].team;
	u8 c = 255;
	u16 m = (u16)(8192UL<<FRAC_BITS);
	for(u8 j=0; j<MAX_ACTORS; j++){
		if(actors[i].team == t)
			continue;
		u16 d;
		if(actors[i].x < actors[j].x){
			d = actors[j].x - actors[i].x;
		}else{
			d = actors[i].x - actors[j].x;
		}
		if(d < m){
			m = d;
			c = j;
		}
	}
	return c;
}

static u8 UpdateAI(u8 i){//returns virtual joypad buttons to press
	u8 s = actors[i].ai_state;
	u8 t;
	u8 output = 0;
	if(s != AI_RESCUE && actors[i].ai_timer)
		actors[i].ai_timer--;

	if(s == AI_PATROL || s == AI_CHASE){
		u8 flap_interval = pgm_read_byte(&ai_flap_interval[actors[i].type-TYPE_BOUNDER]);
		if(((flap_timer+i)%flap_interval) == 0)
			output |= BTN_Y;
	}

	if(s == AI_PATROL){
		t = ClosestEnemy(i);//see if any enemy is close enough to chase
		if(t != 255 && abs(actors[t].x - actors[i].x) < pgm_read_byte(&ai_engage_dist[actors[i].type-TYPE_BOUNDER])){
			actors[i].ai_state = AI_CHASE;
		}else if(actors[i].ai_timer == 0){
			actors[i].ai_timer = pgm_read_byte(&ai_patrol_timeout[actors[i].type-TYPE_BOUNDER]);
		}

		if(actors[i].ai_state != AI_CHASE){
			if((actors[i].state & STATE_RIGHT)){
				output |= BTN_RIGHT;//just the direction, speed limiting by type is handled elsewhere
			}else{//left facing
				output |= BTN_LEFT;
			}
		}
		return output;
	}

	if(s == AI_CHASE){
		t = ClosestEnemy(i);//steer towards closest enemy(we don't stop until AI_DIVE is engaged)
		if(t != 255 && (abs(actors[t].x-actors[i].x) < pgm_read_byte(&ai_engage_dist[actors[i].type-TYPE_HUNTER]))){
			if(actors[t].x > actors[i].x){
				output |= BTN_RIGHT;
			}else{
				output |= BTN_LEFT;
			}
		}
		if(abs(actors[t].x-actors[i].x) < pgm_read_byte(&ai_engage_dist[actors[i].type-TYPE_HUNTER])){//time to dive?
			actors[i].ai_state = AI_DIVE;
			actors[i].ai_timer = pgm_read_byte(&ai_dive_timeout[actors[i].type-TYPE_BOUNDER]);
		}
		return output;
	}

	if(s == AI_DIVE){
		t = ClosestEnemy(i);//steer towards closest enemy
		if(t != 255){
			if(actors[t].x > actors[i].x){
				output |= BTN_RIGHT;
			}else{
				output |= BTN_LEFT;
			}
		}else
			actors[i].ai_timer = 0;

		if(actors[i].ai_timer == 0){//this state is also left any time we collide with the ground
			actors[i].ai_state = AI_PATROL;
			actors[i].ai_timer = pgm_read_byte(&ai_patrol_timeout[actors[i].type-TYPE_BOUNDER]);
		}
		return output;
	}

	if(s == AI_ESCAPE){
		//offscreen respawn logic...
		//do we need this?
		return output;
	}

	if(s == AI_RESCUE){//must not be used by normal/mounted birds
		u8 target = actors[i].ai_timer;//when in rescue mode, this keeps track of the rider actor to rescue
		if(actors[t].x > actors[i].x){
			output |= BTN_RIGHT;
		}else{
			output |= BTN_LEFT;
		}
		if(actors[i].y < actors[target].y && !(actors[i].state & STATE_FLAP))
			output |= BTN_Y;
	}
}

static u8 UpdateBird(u8 i, u8 pad){
	if(!(actors[i].state & STATE_FLAP)){
		if(pad & BTN_Y)
			actors[i].state |= STATE_FLAP;
	}else if(!(pad & BTN_Y)){
		actors[i].state ^= STATE_FLAP;//only allow reflap after button release(30hz max)
	}

	if(actors[i].state & STATE_GROUND){
		if(!(actors[i].state & STATE_SKID)){
			if(actors[i].xv < 0 && (pad & BTN_RIGHT) && actors[i].xv < -SKID_SPEED){
				actors[i].state |= STATE_SKID;
			}else if(actors[i].xv > 0 && (pad & BTN_LEFT) && actors[i].xv > SKID_SPEED){
				actors[i].state |= STATE_SKID;
			}
			if(actors[i].state & STATE_SKID)
				TriggerFx(SND_SKID_LOOP, 255, 1);
		}
		if(actors[i].state & STATE_SKID){//apply friction
			if(actors[i].xv > 0){
				if(actors[i].xv > GROUND_FRICTION){
					actors[i].xv -= GROUND_FRICTION;
				}else
					actors[i].xv = 0;
			}else{
				if(actors[i].xv < -GROUND_FRICTION){
					actors[i].xv += GROUND_FRICTION;
				}else
					actors[i].xv = 0;
			}
			if(actors[i].xv == 0){
				actors[i].state ^= STATE_SKID;
				TriggerFx(SND_SKID_END,255,1);
			}
		}
	}
	if(actors[i].type > TYPE_P4){//limit enemy movement speed by type and AI state
		u8 toff = actors[i].type-TYPE_P4;
		s16 mxv;
		if(actors[i].ai_state == AI_PATROL){
			mxv = (s16)(pgm_read_byte(&ai_patrol_speed[toff])<<FRAC_BITS);
		}else{//AI_DIVE, AI_PATROL, etc
			mxv = (s16)(pgm_read_byte(&ai_chase_speed[toff])<<FRAC_BITS);
		}
		if(actors[i].xv < 0){
			if(actors[i].xv < -mxv)
				actors[i].xv = -mxv;
		}else{
			if(actors[i].xv > mxv)
				actors[i].xv = mxv;
		}
	}
	return 0;
}

static u8 SamplePixel(u8 x, u8 y){
	u8 xo = x%TILE_WIDTH;
	u8 yo = y%TILE_HEIGHT;
	u8 t = vram[((y/TILE_HEIGHT)*VRAM_TILES_H)+(x/TILE_WIDTH)]-RAM_TILES_COUNT;
	u16 toff = (t*TILE_WIDTH*TILE_HEIGHT)+(yo*TILE_WIDTH)+xo;
	return pgm_read_byte(&tile_data[toff]);
}

static u8 ApplyPhysics(u8 i){
	u8 do_bounce = 0;
	if(actors[i].ai_state == AI_DIVE || (actors[i].type >= TYPE_EGG_HUNTER && actors[i].type <= TYPE_EGG_SHADOW_LORD))
		do_bounce = 1;

	if(actors[i].state & STATE_GROUND){
		actors[i].yv = 0;
	}else if(!(actors[i].state & STATE_HELD)){//held by troll
		actors[i].yv += FALL_SPEED;
	}else{
		actors[i].yv += TROLL_PULL_SPEED;
	}

	u16 friction;
	if(actors[i].state & STATE_GROUND){
		if(actors[i].state & STATE_SKID)
			friction = GROUND_FRICTION;
		else
			friction = 0;//keep running until the opposite direction is pressed
	}else
		friction = AIR_FRICTION;

	if(actors[i].xv > 0){
		if(actors[i].xv < friction)
			actors[i].xv = 0;
		else
			actors[i].xv -= friction;

		if(actors[i].xv > MAX_H_SPEED)
			actors[i].xv = MAX_H_SPEED;
	}else{
		if(actors[i].xv > -friction)
			actors[i].xv = 0;
		else
			actors[i].xv += friction;

		if(actors[i].xv < -MAX_H_SPEED)
			actors[i].xv = -MAX_H_SPEED;
	}

	u8 bbxo, bbyo;
	if(actors[i].type >= TYPE_EGG_HUNTER && actors[i].type <= TYPE_EGG_SHADOW_LORD){
		bbxo = 7;
		bbyo = 7;
	}else{
		bbxo = 15;
		bbyo = 15;
	}
	//TODO this is original behavor..but we could cut this in half or less based on velocity checks....
	//probably leave this as ideally, we could match the original collision bugs...
	if(SamplePixel((u8)(actors[i].x>>FRAC_BITS), (u8)((actors[i].y>>FRAC_BITS)+bbyo))){//top side(ground) collision?
		//if(actors[i]
	}else if(SamplePixel((u8)(actors[i].x>>FRAC_BITS), (u8)((actors[i].y>>FRAC_BITS)+0))){//bottom side(ceiling) collision?
		
	}else if(SamplePixel((u8)((actors[i].x>>FRAC_BITS)+bbxo), (u8)(actors[i].y>>FRAC_BITS))){//left side collision?
		
	}else if(SamplePixel((u8)((actors[i].x>>FRAC_BITS)+0), (u8)(actors[i].y>>FRAC_BITS))){//right side collision?
		
	}
	return 0;
}

static void AddScore(u8 a, u8 s, u8 b){
	actors[a].type = TYPE_SCORE;
	actors[a].state = STATE_SCORE_ACTIVE;
	actors[a].frame = s;//TODO
}

static u8 ActorOverlap(u8 a1, u8 w1, u8 h1, u8 a2, u8 w2, u8 h2){
	u8 x1 = actors[a1].x>>FRAC_BITS;
	u8 y1 = actors[a1].y>>FRAC_BITS;
	u8 x2 = actors[a2].x>>FRAC_BITS;
	u8 y2 = actors[a2].y>>FRAC_BITS;
	if((x1+w1 < x2) || (x1 > x2+w2) || (y1+h1 < y2) || (y1 > y2+h2))
		return 0;
	return 1;
}

static u8 UpdateActors(){
	u8 enemies_alive = 0;
	u8 players_alive = 0;
	for(u8 i=0; i<MAX_ACTORS; i++){
		if(!actors[i].state)
			continue;

		u8 type = actors[i].type;
		if(type >= TYPE_P1 && type <= TYPE_SHADOW_LORD){//some type of bird?
			u8 input;
			if(type <= TYPE_P4){
				input = ReadJoypad(TYPE_P4-type);
				players_alive++;
			}else{//enemy
				input = UpdateAI(i);
				enemies_alive++;
			}

			if(actors[i].state & STATE_GROUND){
				actors[i].flight_timer = 1;
			}else if(actors[i].flight_timer < 255){
				actors[i].flight_timer++;
			}

			if(input & BTN_Y){
				if(!(actors[i].state & STATE_FLAP_HELD)){
					actors[i].state |= STATE_FLAP_HELD;
					actors[i].yv += ((actors[i].flight_timer*96)>>FRAC_BITS)-96;
					actors[i].flight_timer = 1;//reset so next flap is strong
				}
			}else if(actors[i].state & STATE_FLAP_HELD){//button released?
				actors[i].state ^= STATE_FLAP_HELD;
			}
			//Collision checks by type to reduce redundant tests...
			if(type >= TYPE_BOUNDER && type <= TYPE_SHADOW_LORD){//regular enemy? check against regular enemies
				for(u8 j=0; j<MAX_ACTORS; j++){
					if(j == i || actors[j].state <= STATE_RESPAWN)
						continue;
					u8 type2 = actors[j].type;
					if(type2 < TYPE_BOUNDER || type2 > TYPE_SHADOW_LORD)
						continue;
					//must be regular enemy
					if(ActorOverlap(i,BIRD_WIDTH,BIRD_HEIGHT,j,BIRD_WIDTH,BIRD_HEIGHT)){//enemy vs enemy
						//TODO
					}
				}
			}else if(type >= TYPE_P1 && type <= TYPE_P4){//check against regular enemies, eggs, riders, and players
				for(u8 j=0; j<MAX_ACTORS; j++){
					if(j == i || actors[j].state <= STATE_RESPAWN)
						continue;
					u8 type2 = actors[j].type;
					if(type2 >= TYPE_BOUNDER && type2 <= TYPE_SHADOW_LORD){
						if(ActorOverlap(i,BIRD_WIDTH,BIRD_HEIGHT,j,BIRD_WIDTH,BIRD_HEIGHT)){//player vs enemy

						}
					}else if(type2 >= TYPE_EGG_HUNTER && type2 <= TYPE_RIDER_SHADOW_LORD){
						if(ActorOverlap(i,BIRD_WIDTH,BIRD_HEIGHT,j,EGG_WIDTH,EGG_HEIGHT)){//player vs egg/rider
							u8 bonus = 0;
							if(type2 <= TYPE_EGG_SHADOW_LORD){
								bonus = (actors[j].state & STATE_EGG_HIT) ? 50:0;//+500 if egg hasn't hit the ground
								if(++eggs[i] > 3)
									eggs[i] = 3;
							}else{//rider
								
							}
							if(bonus)
								TriggerFx(SND_EGG_COLLECT_AIR,255,1);
							else
								TriggerFx(SND_EGG_COLLECT_GROUND,255,1);
							u8 score = 25+(eggs[i]*25);
							//TODO calculate increasing score by number of egg shakes??
							AddScore(j, score, bonus);//this reused the eggs actor(but will be taken if needed elsewhere)
						}
					}else if(type2 >= TYPE_P1 && type2 <= TYPE_P2){
						if(ActorOverlap(i,BIRD_WIDTH,BIRD_HEIGHT,j,BIRD_WIDTH,BIRD_HEIGHT)){//player vs player
							if(actors[i].y < actors[j].y || actors[i].y > actors[j].y){

							}else{//equal height
								if(actors[i].x < actors[j].x){
									actors[i].xv -= LANCE_NUDGE_X_SPEED;
									actors[j].xv += LANCE_NUDGE_X_SPEED;
								}else if(actors[i].x > actors[j].x){
									
								}
								actors[i].xv = -actors[i].xv;
								actors[j].yv = -actors[j].xv;
								if(actors[i].state & STATE_RIGHT)
									actors[i].state ^ STATE_RIGHT;
							}
						}
					}
				}
			}
		}else if(type >= TYPE_EGG_HUNTER && type <= TYPE_EGG_SHADOW_LORD){
			if(actors[i].state & STATE_EGG_FALL){
				if(actors[i].xv == 0 && actors[i].yv == 0){//until it stops moving, don't start counting logic
					actors[i].state = STATE_EGG_LAND;
				}else{//STATE_EGG_LANDED, STATE_EGG_JIGGLE: run timer
					if(actors[i].flight_timer){//time to hatch?
						actors[i].flight_timer--;
					}else{
						actors[i].type += 3;//convert egg type to rider type
					}
				}
			}
		}else if(type == TYPE_PTERODACTYL){
			for(u8 j=0; j<MAX_ACTORS; j++){//check against players, enemies, and pterodactyls
				if(j == i || actors[j].state <= STATE_RESPAWN)
					continue;
				u8 type2 = actors[j].type;
				if(type2 >= TYPE_P1 && type2 <= TYPE_P4){
					if(ActorOverlap(i,PTERO_WIDTH,PTERO_HEIGHT,j,BIRD_WIDTH,BIRD_HEIGHT)){//pterodactyl vs player

					}
				}else if(type2 >= TYPE_HUNTER && type2 <= TYPE_SHADOW_LORD){//regular enemy?
					if(ActorOverlap(i,PTERO_WIDTH,PTERO_HEIGHT,j,BIRD_WIDTH,BIRD_HEIGHT)){//pterodactyl vs enemy

					}
				}else if(type2 = TYPE_PTERODACTYL){//another pterodactyl?
					if(ActorOverlap(i,PTERO_WIDTH,PTERO_HEIGHT,j,PTERO_WIDTH,PTERO_HEIGHT)){//pterodactyl vs pterodactyl

					}
				}
			}
			//continue;//skip physics
		}else if(type == TYPE_EXPLOSION){
			if(--actors[i].flight_timer < 1){
				if(++actors[i].frame < 2){
					actors[i].flight_timer = EXPLODE_FRAME_TIME;
				}else{//finished
					actors[i].state = STATE_UNUSED;
				}
			}
			continue;
		}else if(type == TYPE_SCORE){
			if(--actors[i].flight_timer < 1){
				actors[i].state = STATE_UNUSED;
			}
			continue;
		}

		ApplyPhysics(i);
	}
	return enemies_alive;
}

static u8 checkWorldX(u8 i){//check player x movement against world geometry
	for(u8 y = 1; y <= 7; y++){//check y coordinates 1 pixel in from top and bottom
		//Check collision 2 pixels in from each side (but don't check collision if it's offscreen)
		u16 x = (u16)(actors[i].x + actors[i].xv)/32;
		if(x+8 < 128 && x-8 < 256){
		//	if(arduboy.getPixel(x+2, (u16)actors[i].y/32+y) == WHITE || arduboy.getPixel(x+6, (u16)actors[i].y/32+y) == WHITE))
		//			return 1;
		}
	}
	return 0;
}

static u8 checkWorldY(u8 i){//check player y movement against world geometry
	for(u8 y = 1; y <= 7; y++){//check y coordinates 1 pixel in from/ top and bottom
		//Check collision 2 pixels in from each side
		//if(arduboy.getPixel((u16)actors[i].x/32+2, (u16)(actors[i].y + actors[i].yv)/32+y) == WHITE ||
		//		arduboy.getPixel((u16)actors[i].x/32+6, (u16)(actors[i].y + actors[i].yv)/32+y) == WHITE){
		//			return 1;
		//}
	}
	return 0;
}

static void Intro(){
	SetTileTable(tile_data);
	SetFontTilesIndex(0);
	ClearVram();
return;
	Print(4,4,PSTR("NON#PROFIT GPL V3 FAN#GAME"));
	Print(6,5,PSTR("GITHUB%COM+WEBER21W+JOUST"));
	Print(4,8,PSTR("BASED ON ARDUBOY JOUSTISH"));
	Print(6,9,PSTR("BY WUUFF 2018"));
	Print(4,13,PSTR("UZEBOX RECREATION"));
	Print(6,14,PSTR("LEE WEBER 2025"));
	FadeIn(1,1);
	WaitVsync(120);
	FadeOut(2,1);
	FadeIn(2,0);
}

static void LoadRamTilesP(u16 roff, u16 len, const char *d){
	while(len--)
		ram_tiles[roff++] = pgm_read_byte(d++);
}

static void ClearText(){
	for(u8 y=9; y<18; y++){
		for(u8 x=3; x<29; x++){
			u8 t = vram[x+(y*VRAM_TILES_H)];
			if(t < RAM_TILES_COUNT+59)
				vram[x+(y*VRAM_TILES_H)] = RAM_TILES_COUNT;
		}
	}
}

static void NextLevel(){
	wave++;
	DrawBG();
	wave_action_timer = 0;
	wave_action = pgm_read_byte(wave_actions[++wave]);
	troll_target = 255;
}

static void UpdateTroll(){
return;
	if(wave < 3)
		return;

	u8 t = vram[(PLAT7_Y*VRAM_TILES_H)+(PLAT7_X-1)]-RAM_TILES_COUNT;
	if(t){
		troll_target = 255;//if part of bridge is still drawn, wait
		return;
	}
	troll_timer++;

	if(troll_target != 255){


		if(troll_timer == TROLL_STEP_TIME){//time to start following target?
			SetTile(FLAME_L_X,FLAME_Y+0,0);//erase flame and draw hand
			SetTile(FLAME_L_X,FLAME_Y+1,0);
			SetTile(FLAME_R_X,FLAME_Y+0,0);
			SetTile(FLAME_R_X,FLAME_Y+1,0);
		}
		u8 f = troll_timer/TROLL_STEP_TIME;
		if(f){
			if(f > 4)//frame 0 draws normal fire..
				f = 5;//last frame is the actual grab..
			u8 tx = actors[troll_target].x;
			u8 ty = actors[troll_target].y+16+((5-f)*3);
			if(ty > LAVA_Y)
				ty = LAVA_Y;
			u8 moff = ((f-1)*2)+2;
			SetSprite(tx+0,ty+0,pgm_read_byte(&troll_map[moff++]),0);
			SetSprite(tx+8,ty+0,pgm_read_byte(&troll_map[moff++]),0);
			moff += 8;
			SetSprite(tx+0,ty+8,pgm_read_byte(&troll_map[moff++]),0);
			SetSprite(tx+8,ty+8,pgm_read_byte(&troll_map[moff++]),0);
		}
		u8 ay = actors[troll_target].y>>FRAC_BITS;
		if(ay >= LAVA_Y_SINK || ay < TROLL_Y_LIMIT){//target is sinking or out of range, let go
			troll_target = 255;
			return;
		}

	}else{
		/*for(u8 i=0; i<MAX_ACTORS; i++){//check for targets in range
			u8 ax = actors[i].x>>FRAC_BITS;
			if(ax < TROLL_XL_LIMIT || ax > TROLL_XR_LIMIT){
				troll_target = i;
				troll_timer = 0;
				break;
			}
		}*/
		if(troll_target == 255){//just draw animated flame in normal positions(left and right)
			u8 moff = 2+((troll_timer>>3)%4);
			SetTile(FLAME_L_X,SCREEN_TILES_V-2,pgm_read_byte(&flame_tile_map[moff+0]));
			SetTile(FLAME_L_X,SCREEN_TILES_V-1,pgm_read_byte(&flame_tile_map[moff+4]));
			SetTile(FLAME_R_X,SCREEN_TILES_V-2,pgm_read_byte(&flame_tile_map[moff+0]));
			SetTile(FLAME_R_X,SCREEN_TILES_V-1,pgm_read_byte(&flame_tile_map[moff+4]));
		}//else update targeting next tick
	}
}

static u8 WaveTransition(){
	if(game_flags & GF_INFINITE_LIVES){
		lives[0] = lives[1] = 9;
	}
	if(wave_action_timer > 180){
		wave_action = WACTION_NULL;
		ClearText();
		return 0;
	}
	++wave_action_timer;

	if((actors[0].state & STATE_SURVIVED) || (actors[0].state & STATE_SURVIVED)){
		if((actors[0].state & STATE_SURVIVED)){
			actors[0].state ^= STATE_SURVIVED;
			Score(0,SCORE_SURVIVAL);
		}
		if((actors[1].type >= TYPE_P1 && actors[1].type <= TYPE_P4) && (actors[1].state & STATE_SURVIVED)){
			actors[1].state ^= STATE_SURVIVED;
			Score(1,SCORE_SURVIVAL);
		}
		game_state |= GS_WAVE_SURVIVED;
	}
	if((game_state & GS_WAVE_SURVIVED)){
		Print(SURVIVE_X,SURVIVE_Y,PSTR("COLLECT 3000 SURVIVAL POINTS"));
		if(wave_action_timer == 120){
			game_state ^= GS_WAVE_SURVIVED;
			wave_action_timer = 0;//now display next round text as normal
			return 1;
		}
	}
	if((wave_action & WACTION_INTRO)){

		TriggerFx(SND_NEW_GAME,255,1);
		Print(WAVE_X-4,WAVE_Y+4,PSTR("PREPARE TO JOUST"));
		if(wave_action_timer > 45)
			Print(WAVE_X-2,WAVE_Y+6,PSTR("BUZZARD BAIT!"));
	}else if(wave_action & WACTION_RAISE_LAVA){
		u8 t = wave_action_timer/30;
		const char *lmap;
		const char *rmap;
		if(t < 2){
			lmap = (t==0)?bridgela_map:bridgelb_map;
			rmap = (t==0)?bridgera_map:bridgerb_map;
		}else{
			if(t >= 4){
				lmap = bridgele_map;
				rmap = bridgere_map;
			}else{
				lmap = (t==2)?bridgelc_map:bridgeld_map;
				rmap = (t==2)?bridgerc_map:bridgerd_map;
			}
		}
		DrawMap(BRIDGEL_X,BRIDGE_Y,lmap);
		DrawMap(BRIDGER_X,BRIDGE_Y,rmap);
	}else if((wave_action & WACTION_BURN_BRIDGE)){
//TriggerFx(1,100,1);
		u8 wo = wave_action_timer>>4;
	//	u8 wt = 
		for(u8 i=0; i<PLAT7_X; i++){//redraw lava/bridge since RestoreRamTiles() clobbers if sprites are drawn over..
			SetTile(i,SCREEN_TILES_V-1,TILE_LAVA_LVL4);
			SetTile(SCREEN_TILES_H-i,SCREEN_TILES_V-1,TILE_LAVA_LVL4);
			if(i>((wo/8)+1)){
				SetTile(i,PLAT7_Y,TILE_BRIDGE_MID);
				SetTile(SCREEN_TILES_H-i,PLAT7_Y,TILE_BRIDGE_MID);
			}
		}
		if(wo < ((PLAT7_X*8)-8)<<4){
			u8 moff = 2+((wave_action_timer>>3)%4);
			SetSprite(wo,((BRIDGE_Y+0)*8),pgm_read_byte(&flame_map[moff+0]),0);
			SetSprite(wo,((BRIDGE_Y+1)*8),pgm_read_byte(&flame_map[moff+4]),0);
			SetSprite((SCREEN_TILES_H*TILE_WIDTH)-8-wo,((BRIDGE_Y+0)*8),pgm_read_byte(&flame_map[moff+0]),0);
			SetSprite((SCREEN_TILES_H*TILE_WIDTH)-8-wo,((BRIDGE_Y+1)*8),pgm_read_byte(&flame_map[moff+4]),0);
			if(wo%8 > 2){
			//	SetTile(wo,((BRIDGE_Y+0)*8),'Z'-32+1);
			}
			return 0;//don't start round until this is done
		}else
			wave_action ^= WACTION_BURN_BRIDGE;
//ResetSprites();
	}
	if((wave_action & WACTION_SURVIVAL)){
		for(u8 i=0; i<MAX_PLAYERS; i++){
			if(actors[i].type >= TYPE_P1 && actors[i].type <= TYPE_P4)
				actors[i].state |= STATE_SURVIVED;
		}
		wave_action ^= WACTION_SURVIVAL;
	}
	if(wave != 1){
		if((wave%5) == 0){
			Print(WAVE_X-1,WAVE_Y+4,PSTR("EGG WAVE"));
		}else if((wave%5) == 2){
			Print(WAVE_X-3,WAVE_Y+4,PSTR("SURVIVAL WAVE"));
		}else if((wave%5) == 3 && wave > 7){
			Print(WAVE_X-8,WAVE_Y+4,PSTR("BEWARE THE \"UNBEATABLE\","));
			Print(WAVE_X-3,WAVE_Y+6,PSTR("PTERODACTYL"));
		}
	}

	if((wave_action & (WACTION_PLAT1|WACTION_PLAT2|WACTION_PLAT3|WACTION_PLAT5))){
		if(wave_action_timer == 20 || wave_action_timer == 40 || wave_action_timer == 60){

			if((wave_action & WACTION_PLAT1) && (vram[PLAT1_X+(PLAT1_Y*VRAM_TILES_H)] != RAM_TILES_COUNT)){
				if(wave_action_timer == 60)//last dissolve frame already drawn?
					DrawMap(PLAT1_X,PLAT1_Y,plat1d_map);//blank it
				else
					DrawMap(PLAT1_X,PLAT1_Y,(wave_action_timer==20)?plat1b_map:plat1c_map);//otherwise draw the next dissolve frame
			}
			if((wave_action & WACTION_PLAT2) && (vram[PLAT2_X+(PLAT2_Y*VRAM_TILES_H)] != RAM_TILES_COUNT)){
				if(wave_action_timer == 60)
					DrawMap(PLAT2_X,PLAT2_Y,plat2d_map);
				else
					DrawMap(PLAT2_X,PLAT2_Y,(wave_action_timer==20)?plat2b_map:plat2c_map);
			}
			if((wave_action & WACTION_PLAT3) && (vram[PLAT3_X+(PLAT3_Y*VRAM_TILES_H)] != RAM_TILES_COUNT)){
				if(wave_action_timer == 60)
					DrawMap(PLAT3_X,PLAT3_Y,plat3d_map);
				else
					DrawMap(PLAT3_X,PLAT3_Y,(wave_action_timer==20)?plat3b_map:plat3c_map);
			}
			if((wave_action & WACTION_PLAT5) && (vram[PLAT5_X+(PLAT5_Y*VRAM_TILES_H)] != RAM_TILES_COUNT)){
				if(wave_action_timer == 60)
					DrawMap(PLAT5_X,PLAT5_Y,plat5d_map);
				else
					DrawMap(PLAT5_X,PLAT5_Y,(wave_action_timer==20)?plat5b_map:plat5c_map);
			}
		}
	}
	return 1;
}

static void ResetActors(u8 s){
	for(u8 i=s; i<MAX_ACTORS; i++){
		actors[i].state = STATE_UNUSED;
	}
}

static void ResetSprites(){
	for(u8 i=0; i<MAX_SPRITES; i++){
		sprites[i].flags = SPRITE_OFF;
		sprites[i].y = SCREEN_TILES_H*8;
	}
	sprite_count = 0;
}

static void SetSprite(u8 x, u8 y, u8 t, u8 f){
	sprites[sprite_count].x = x;
	sprites[sprite_count].y = y;
	sprites[sprite_count].tileIndex = t;
	sprites[sprite_count++].flags = f;
}

static void DrawBird(u8 x, u8 y, u8 t, u8 f, u8 o){
	u8 moff = 2+(t*28)+(f*2);
	if(o){//facing left
		SetSprite(x+8,y+0,pgm_read_byte(&bird_map[moff++]),SPRITE_FLIP_X);
		SetSprite(x+0,y+0,pgm_read_byte(&bird_map[moff]),SPRITE_FLIP_X);
		moff += 13;
		SetSprite(x+8,y+8,pgm_read_byte(&bird_map[moff++]),SPRITE_FLIP_X);
		SetSprite(x+0,y+8,pgm_read_byte(&bird_map[moff]),SPRITE_FLIP_X);
	}else{//facing right
		SetSprite(x+0,y+0,pgm_read_byte(&bird_map[moff++]),0);
		SetSprite(x+8,y+0,pgm_read_byte(&bird_map[moff]),0);
		moff += 13;
		SetSprite(x+0,y+8,pgm_read_byte(&bird_map[moff++]),0);
		SetSprite(x+8,y+8,pgm_read_byte(&bird_map[moff]),0);
	}
}

static void DrawBirds(){

}

static u8 TitleScreen(){
	u16 idle_ticks = 0;
	u8 cursor = 0;
	u8 code_pos[2] = {0,0};
	u16 padstate = 0;
	u16 oldpadstate = 0;
	while(1){

		SetTileTable(title_data);
		LoadRamTilesP(0,64,tile_data+(10*64));//load cursor
		ClearVram();
		DrawMap(3,0,title_map);
		for(u8 i=0; i<3; i++)//clear cursor
			SetTile(10,12+(i*2),0);

		vram[10+((12+(cursor*2))*VRAM_TILES_H)] = 0;//draw cursor with ram_tile
		WaitVsync(1);

		oldpadstate = padstate;
		padstate = ReadJoypad(0);

		if(padstate){
			if(++idle_ticks > 5*60){
				idle_ticks = 0;
				HighScores();
				continue;
			}

		}else
			idle_ticks = 0;

		if(padstate && !oldpadstate){
			if(padstate == pgm_read_word(&sound_test_code[code_pos[0]++])){
				if(code_pos[0] == sizeof(sound_test_code)/2){
					code_pos[0] = 0;
					SoundTest();
					continue;
				}
			}else
				code_pos[0] = 0;
			if(padstate == pgm_read_word(&konami_code[code_pos[1]++])){
				if(code_pos[1] == sizeof(konami_code)/2){
					code_pos[1] = 0;
					FadeIn(3,0);
					if(game_flags & GF_INFINITE_LIVES)
						TriggerFx(SND_DISSOLVE,255,1);
					else
						TriggerFx(SND_PTERO_SCREAM,255,1);
					game_flags ^= GF_INFINITE_LIVES;
				}
			}else
				code_pos[1] = 0;
		}
		if((padstate & BTN_START) && !(oldpadstate & BTN_START))
			break;

		if((padstate & BTN_SELECT) && !(oldpadstate & BTN_SELECT)){
			if(++cursor > 2)
				cursor = 0;
		}
	}
	FadeOut(2,1);
	SetTileTable(tile_data);
	ClearVram();
	FadeIn(2,0);
	return cursor;
}

static void SoundTest(){
	ClearVram();
	SetTileTable(tile_data);
	FadeIn(1,0);
	u8 s = 0;
	Print(1,3,PSTR("---------SOUND TEST---------"));
	Print(5,5,PSTR("START & QUIT"));
	Print(5,6,PSTR("    B & PLAY"));
	
	while(1){
		WaitVsync(1);
		oldpad[0] = pad[0];
		pad[0] = ReadJoypad(0);
		if((pad[0] & BTN_UP) && !(oldpad[0] & BTN_UP)){
			s++;
			if(s >= PATCH_COUNT)
				s = PATCH_COUNT-1;
		}else if((pad[0] & BTN_DOWN) && !(oldpad[0] & BTN_DOWN)){
			s--;
			if(s == 255)//rollover
				s = PATCH_COUNT-1;
		}else if((pad[0] & (BTN_B)) && !(oldpad[0] & (BTN_B))){
			TriggerFx(s,255,1);
		}else if((pad[0] & BTN_START) && !(oldpad[0] & BTN_START)){
			break;
		}
		PrintByte(15,10,s,1);
		Print(10,10,PSTR("SFX "));
	}
	FadeOut(1,1);
	FadeIn(2,0);
}

static void RestoreRamTiles(){//Using -DRTLIST_ENABLE=0 to save 3*RAM_TILES_COUNT bytes, so we must manually restore ram_tile indices back to flash/BG tile ones...
	u8 *ptr = vram;
	u16 cnt = VRAM_SIZE;
	const u8 thr = RAM_TILES_COUNT;
	u8 t;

	asm volatile(
		"0:\n\t"
		"sbiw %1, 2\n\t"              /* cnt -= 2 */
		"brlo 1f\n\t"                 /* if <2 left, tail */

		/* byte 0 */
		"ld   %0, Z\n\t"
		"cp   %0, %3\n\t"
		"brsh 2f\n\t"
		"mov  %0, %3\n\t"
		"2:\n\t"
		"st   Z+, %0\n\t"

		/* byte 1 */
		"ld   %0, Z\n\t"
		"cp   %0, %3\n\t"
		"brsh 3f\n\t"
		"mov  %0, %3\n\t"
		"3:\n\t"
		"st   Z+, %0\n\t"

		"rjmp 0b\n\t"

		/* tail: 0..1 bytes */
		"1:\n\t"
		"adiw %1, 2\n\t"              /* restore cnt to 0..1 */
		"sbiw %1, 0\n\t"              /* Z=1 if cnt==0 */
		"breq 9f\n\t"

		/* one leftover */
		"ld   %0, Z\n\t"
		"cp   %0, %3\n\t"
		"brsh 4f\n\t"
		"mov  %0, %3\n\t"
		"4:\n\t"
		"st   Z+, %0\n\t"

		"9:\n\t"
		: "=&r"(t),        /* %0: temp */
		  "+w"(cnt),       /* %1: 16-bit counter (SBIW/ADIW ok) */
		  "+z"(ptr)        /* %2: Z pointer (r31:r30) */
		: "r"(thr)         /* %3: threshold register */
		: "cc", "memory"	);
}

void main(){
	SetMasterVolume(240);
	SetSpritesTileTable(sprite_data);
	InitMusicPlayer(patches);
	InitHighScores();
	Intro();
	u8 t;
//TITLE_TOP:
	t = TitleScreen();
	SetTileTable(tile_data);
	SetFontTilesIndex(0);
	ResetActors(0);
	wave = 0;
	score[0] = score[1] = 0;
	lives[0] = 5;
	actors[0].state = 1;
	if(t == 1)//2P game?
		lives[1] = 5;
	TriggerFx(SND_NEW_GAME,255,1);
GAME_TOP:
	NextLevel();
//WAVE_TOP:
	SoundTest();
	round_ticks = 4*60;
	while(round_ticks--){
		flap_timer++;
		WaitVsync(1);
		RestoreRamTiles();
		ResetSprites();
		if(WaveTransition())
			round_ticks++;

		UpdateActors();
		UpdateTroll();
		DrawLives(255);
		DrawScore(255);
	}
	goto GAME_TOP;
}

static u8 DemoRead(){
	return pgm_read_byte(&demo_data[demo_pos++]);
}

static void DemoPlay(){
	wave = DemoRead();
	u16 t = DemoRead()<<8;//get 16bit seed...
	t |= DemoRead();
	GetPrngNumber(t);
	demo_action = 0;
	demo_action_len = 0;
}

static void DemoUpdatePad(){
	if(demo_action_len){
		demo_action_len--;
		//return demo_action
	}
}

#if (DEMO_RECORD == 1)
static void DemoWrite(u8 d){
	WriteEeprom(demo_pos++,d);
}
#endif