/* Full native puzzle route; active patrols are checked before isolating inputs. */
static void room15_walk(unsigned n,uint16_t pad){while(n--)walk(pad);}
static void room15_pull(unsigned n){
 for(unsigned i=0;i<n;++i){
  if(i && !(i%2)){tick(0,0);tick(BTN_B,BTN_B);}
  walk(BTN_B|BTN_DOWN);
 }
 tick(0,0);
}
static void verify_room15(void){
 MoleVideoBegin();start_gameplay();room13_door_open=1;start_route_room(ROOM_SURRENDER_GROVE,9,6);MoleVideoPresent();
 tick(BTN_RIGHT,0);assert(current_room==ROOM_BOSS_APPROACH && player_cell_x==0 && player_cell_y==6);dump();
 assert(room_ball_count()==4 && room_enemy_count()==5 && !ball_is_cabbage(2));
 assert(mole_sprites[24].x<160 && mole_sprites[28].x==142);
 for(unsigned i=0;i<90;++i)tick(0,0);dump();
 /* Stress the sprite budget with a moving ball and all five patrols. */
 MoleVideoBegin();room_balls[0].cell_x=1;room_balls[0].cell_y=6;
 room_balls[0].pixel_x=16;room_balls[0].pixel_y=96;
 throw_dx=1;throw_dy=0;begin_ball_motion(0,2,6,BALL_MOTION_THROW);MoleVideoPresent();
 for(unsigned i=0;i<120;++i){invulnerable_tick=255;tick(0,0);if(!(i%30))dump();}
 MoleVideoBegin();start_route_room(ROOM_BOSS_APPROACH,0,6);MoleVideoPresent();
 for(unsigned i=0;i<5;++i)room5_enemies[i].alive=0;
 assert(ball_target_blocked(1,5,4) && !room15_door_open);
 room15_walk(2,BTN_RIGHT);room15_walk(4,BTN_UP);
 tick(BTN_UP,0);tick(BTN_B,BTN_B);assert(held_ball==0);room15_pull(4);
 assert(player_cell_y==6 && room_balls[0].cell_y==5);
 walk(BTN_LEFT);walk(BTN_UP);room15_walk(3,BTN_RIGHT);
 assert(room_balls[0].cell_x==5 && room_balls[0].cell_y==5);
 walk(BTN_DOWN);walk(BTN_RIGHT);walk(BTN_UP);
 assert(room15_door_open==2 && room15_consumed_balls==1 && !room_balls[0].active);
 assert(room_static_solid(5,1) && !room_static_solid(5,4));dump();
 room15_walk(2,BTN_RIGHT);room15_walk(3,BTN_UP);
 tick(BTN_UP,0);tick(BTN_B,BTN_B);assert(held_ball==2);room15_pull(4);
 walk(BTN_RIGHT);walk(BTN_UP);room15_walk(2,BTN_LEFT);
 walk(BTN_DOWN);walk(BTN_LEFT);room15_walk(4,BTN_UP);
 assert(room15_door_open==3 && room15_consumed_balls==5 && !room_balls[2].active);
 assert(!room_static_solid(5,1) && !room_static_solid(5,4));dump();
 /* Read both original messages through the modal interaction. */
 walk(BTN_LEFT);tick(BTN_UP,0);tick(BTN_B,BTN_B);assert(screen==SCREEN_SIGN);dump();
 MoleVideoBegin();update_sign(BTN_B);MoleVideoPresent();
 walk(BTN_RIGHT);dig();tick(0,0);assert(screen==SCREEN_SIGN && room15_advice_seen);dump();
 MoleVideoBegin();update_sign(BTN_A);MoleVideoPresent();
 room15_advice_seen=0;facing_y=-1;tick(BTN_B,BTN_B);assert(screen==SCREEN_SIGN && room15_advice_seen);
 MoleVideoBegin();update_sign(BTN_B);MoleVideoPresent();tick(0,0);assert(screen==SCREEN_GAMEPLAY);dig();
 /* Stop at the boundary; the boss handoff has a separate combat fixture. */
 walk(BTN_UP);walk(BTN_UP);assert(current_room==ROOM_BOSS_APPROACH && player_cell_y==0);
 room15_walk(5,BTN_DOWN);room15_walk(4,BTN_LEFT);room15_walk(2,BTN_UP);
 assert(player_cell_x==1 && player_cell_y==3);dig();dig();walk(BTN_UP);
 tick(BTN_UP,0);tick(BTN_B,BTN_B);assert(held_ball==1);charge_object();tick(BTN_B|BTN_DOWN,0);
 for(unsigned i=0;i<90;++i)tick(0,0);
 assert(room15_collected_cabbages==1 && quest_cabbages==1);dump();
 room15_walk(4,BTN_DOWN);room15_walk(7,BTN_RIGHT);room15_walk(3,BTN_UP);
 assert(player_cell_x==8 && player_cell_y==3);dig();dig();walk(BTN_UP);
 tick(BTN_UP,0);tick(BTN_B,BTN_B);assert(held_ball==3);charge_object();tick(BTN_B|BTN_DOWN,0);
 for(unsigned i=0;i<90;++i)tick(0,0);
 assert(room15_collected_cabbages==5 && quest_cabbages==2);dump();
 room15_walk(4,BTN_DOWN);room15_walk(7,BTN_LEFT);
 /* Persist both independently consumed balls, then reset stones on death. */
 walk(BTN_LEFT);tick(BTN_LEFT,0);
 assert(current_room==ROOM_SURRENDER_GROVE && player_cell_x==9 && player_cell_y==6);
 tick(BTN_RIGHT,0);assert(current_room==ROOM_BOSS_APPROACH && !room_balls[0].active && !room_balls[1].active && !room_balls[2].active);
 for(unsigned i=0;i<60;++i)tick(0,0);assert(!room_balls[0].active && !room_balls[2].active);dump();
 MoleVideoBegin();reset_room5_after_death();MoleVideoPresent();
 assert(!room15_door_open && !room15_consumed_balls && room15_collected_cabbages==5 && room_balls[0].active && room_balls[2].active);dump();
 quest_surrender=3;item_choice=2;pause_choice=0;screen=SCREEN_RECOVERY;
 MoleVideoBegin();update_recovery(BTN_A);MoleVideoPresent();
 assert(room15_door_open==3 && room15_consumed_balls==5 && quest_surrender==1 && skipped_room==15);
 for(unsigned i=0;i<5;++i)assert(!room5_enemies[i].alive);
 tick(BTN_LEFT,0);assert(current_room==ROOM_SURRENDER_GROVE && !room15_door_open && !room15_consumed_balls);
 tick(BTN_RIGHT,0);assert(room_balls[0].active && room_balls[2].active && !room_balls[1].active && !room_balls[3].active);dump();
 MoleVideoBegin();start_gameplay();MoleVideoPresent();assert(!room15_collected_cabbages);
 puts("PASS room 1-15: five patrols, full two-ball/two-stone puzzle, both signs, cabbage scoring, return, persistence and death reset");
}
