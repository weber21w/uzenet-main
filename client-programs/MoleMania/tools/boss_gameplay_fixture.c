/* Real game/compositor encounter checks. Timers/locations isolate edge cases. */
static void boss_place(uint8_t x,uint8_t y) {
 player_cell_x=x;player_cell_y=y;player_x=target_x=x*16;
 player_y=target_y=y*16-PLAYER_Y_BIAS;player_action=ACTION_NONE;
}
static void verify_boss(void) {
 MoleVideoBegin();start_gameplay();room15_door_open=3;start_route_room(ROOM_BOSS_APPROACH,5,0);MoleVideoPresent();
 tick(BTN_UP,0);assert(IN_BOSS && boss_hp==4 && !boss_won);dump();
 assert(room_ball_count()==2 && !room_has_cabbages() && room_enemy_count()==2);
 assert(room_balls[0].active && room_balls[1].active);
 tick(BTN_A,BTN_A);assert(!underground && player_action==ACTION_NONE);
 /* Early exit is closed. */
 boss_place(4,7);tick(BTN_DOWN,0);assert(IN_BOSS && player_cell_y==7);
 /* Normal controller pull places a pin at the marked landing location. */
 boss_place(4,4);boss_tick=0;boss_air=0;invulnerable_tick=255;
 walk(BTN_LEFT);assert(player_cell_x==3 && player_cell_y==4 && facing==-1);
 boss_x=48;boss_y=64;boss_air=1;boss_tick=0;
 tick(BTN_B,BTN_B);assert(held_ball==0);
 walk(BTN_B|BTN_RIGHT);tick(0,0);
 assert(room_balls[0].cell_x==3 && room_balls[0].cell_y==4 && held_ball==BALL_NONE);
 while(boss_air)tick(0,0);
 assert(boss_hp==3 && !boss_won);dump();
 /* Throws cannot damage the boss in midair. */
 boss_air=1;boss_tick=30;moving_ball=0;ball_motion=BALL_MOTION_THROW;
 room_balls[0].pixel_x=room5_enemies[0].pixel_x;room_balls[0].pixel_y=room5_enemies[0].pixel_y;
 ball_hits_enemies(0);assert(room5_enemies[0].alive && boss_hp==3);
 moving_ball=BALL_NONE;ball_motion=BALL_MOTION_NONE;
 /* A marked spot without a pin is a miss; apples move and hurt normally. */
 boss_x=80;boss_y=80;boss_tick=239;room5_enemies[0].pixel_x=80;room5_enemies[0].pixel_y=80;
 tick(0,0);assert(boss_hp==3 && !boss_air);
 boss_stun=0;boss_tick=31;tick(0,0);assert(room5_enemies[1].alive);dump();
 boss_place(4,5);room5_enemies[1].pixel_x=64;room5_enemies[1].pixel_y=80;
 invulnerable_tick=0;check_player_enemy_collision();assert(player_health==3 && player_action==ACTION_HURT);
 /* Complete the four-hit model with isolated landing collisions. */
 boss_place(6,5);invulnerable_tick=255;
 room_balls[0].pixel_x=48;room_balls[0].pixel_y=64;
 for(unsigned hit=0;hit<3;hit++){
  boss_x=48;boss_y=64;room5_enemies[0].pixel_x=48;room5_enemies[0].pixel_y=64;
  boss_air=1;boss_tick=239;tick(0,0);dump();
 }
 assert(boss_won && !boss_hp && !room5_enemies[0].alive && !room5_enemies[1].alive);
 assert(player_health==PLAYER_MAX_HEALTH && !room_static_solid(4,8));
 boss_place(4,7);walk(BTN_DOWN);tick(BTN_DOWN,0);
 assert(current_room==ROOM_BOSS_APPROACH && player_cell_y==0 && boss_won);dump();
 tick(BTN_UP,0);assert(IN_BOSS && !room5_enemies[0].alive && boss_won);
 /* Death resets a live encounter and its pins; a new game clears the win. */
 boss_won=0;player_health=0;MoleVideoBegin();reset_room5_after_death();MoleVideoPresent();
 assert(IN_BOSS && boss_hp==4 && room_balls[0].cell_x==2 && room_balls[1].cell_x==7);
 boss_place(1,4);tick(0,0);assert(!player_health && player_action==ACTION_HURT);
 MoleVideoBegin();start_gameplay();MoleVideoPresent();assert(!boss_won);
 puts("PASS Kangaroon: handoff, controller pin pull, landing hit/miss, airborne immunity, apple damage, defeat, return, persistence and death reset");
}
