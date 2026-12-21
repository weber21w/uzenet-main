/* Native room replay; enemies are disabled only for deterministic puzzle steps. */
static void verify_room13(void) {
 MoleVideoBegin();start_gameplay();room12_door_open=1;start_route_room(ROOM_RECOVERY_GROVE,1,0);MoleVideoPresent();
 tick(BTN_UP,0);assert(current_room==ROOM_SURRENDER_GROVE && player_cell_x==1 && player_cell_y==8);dump();
 assert(room_ball_count()==4 && room_enemy_count()==4 && room_fixed_ball_hole(2,7) && room_fixed_ball_hole(8,7));
 for(unsigned i=0;i<90;i++)tick(0,0);dump();
 /* Active enemies are checked above. Isolate the underground item route. */
 for(unsigned i=0;i<4;i++)room5_enemies[i].alive=0;
 walk(BTN_UP);walk(BTN_UP);walk(BTN_UP);walk(BTN_UP);walk(BTN_UP);walk(BTN_RIGHT);
 assert(player_cell_x==2 && player_cell_y==3);dig();walk(BTN_UP);
 /* The western cave is separated from the item by bedrock. Surface around it. */
 dig();walk(BTN_RIGHT);walk(BTN_RIGHT);walk(BTN_RIGHT);walk(BTN_RIGHT);walk(BTN_RIGHT);walk(BTN_RIGHT);
 assert(player_cell_x==8 && player_cell_y==2);dig();walk(BTN_UP);tick(0,0);
 assert(underground && player_cell_x==8 && player_cell_y==1 && quest_surrender==3);dump();
 tick(BTN_UP,0);tick(BTN_B,BTN_B);assert(screen==SCREEN_SIGN && scene_id==(uintptr_t)room13_surrender_hint_map);dump();
 MoleVideoBegin();update_sign(BTN_B);MoleVideoPresent();
 quest_cabbages=14;
 for(unsigned recovery=0;recovery<2;recovery++)for(unsigned choice=0;choice<3;choice++) {
  if(!recovery && choice==1)continue;
  quest_recovery=recovery?3:1;pause_choice=choice;
  unsigned menu=recovery?2+choice:(choice==2);
  MoleVideoBegin();draw_pause();MoleVideoPresent();dump();
  assert(MoleVideoGetTile(5,9)==pgm_read_byte(room13_menu_digits+menu*11+1));
  assert(MoleVideoGetTile(6,9)==pgm_read_byte(room13_menu_digits+menu*11+4));
 }
 quest_recovery=1;
 MoleVideoBegin();pause_gameplay();update_pause(BTN_UP);MoleVideoPresent();assert(pause_choice==2);
 MoleVideoBegin();update_pause(BTN_A);MoleVideoPresent();dump();assert(item_choice==2 && screen==SCREEN_RECOVERY);
 MoleVideoBegin();update_recovery(BTN_RIGHT);MoleVideoPresent();dump();
 MoleVideoBegin();update_recovery(BTN_A);MoleVideoPresent();assert(screen==SCREEN_PAUSE && quest_surrender==3 && !room13_door_open);
 MoleVideoBegin();update_pause(BTN_A);update_recovery(BTN_B);MoleVideoPresent();assert(quest_surrender==3);
 MoleVideoBegin();update_pause(BTN_A);update_recovery(BTN_A);MoleVideoPresent();dump();
 assert(quest_surrender==1 && room13_door_open && skipped_room==13 && underground && !room_balls[0].active);
 /* Leaving a surrendered room must not mark it permanently solved. */
 MoleVideoBegin();start_route_room(ROOM_SURRENDER_GROVE,1,8);MoleVideoPresent();
 assert(!room13_door_open && !skipped_room && quest_surrender==1 && room_balls[0].active);
 tick(BTN_DOWN,0);assert(current_room==ROOM_RECOVERY_GROVE && room12_door_open);
 tick(BTN_UP,0);assert(current_room==ROOM_SURRENDER_GROVE && quest_surrender==1);
 /* Cabbages cannot break the interior stone; a black ball can. */
 assert(ball_target_blocked(1,8,6) && !room13_door_open);
 for(unsigned i=0;i<4;i++)room5_enemies[i].alive=0;
 room_balls[0].cell_x=8;room_balls[0].cell_y=5;room_balls[0].pixel_x=128;room_balls[0].pixel_y=80;
 throw_dx=0;throw_dy=1;
 assert(!ball_target_blocked(0,8,6));begin_ball_motion(0,8,6,BALL_MOTION_THROW);
 for(unsigned i=0;i<30;i++)tick(0,0);
 assert(room13_door_open && !room_balls[0].active && !room_static_solid(8,6));dump();
 MoleVideoBegin();start_room13();MoleVideoPresent();assert(room13_door_open && !room_balls[0].active);
 MoleVideoBegin();reset_room5_after_death();MoleVideoPresent();assert(!room13_door_open && quest_surrender==1);dump();
 /* Solve from the southern entrance with the original object positions.
  * Push the ball north first, then flip it backward into the east corridor. */
 MoleVideoBegin();start_gameplay();start_room13();MoleVideoPresent();
 for(unsigned i=0;i<4;i++)room5_enemies[i].alive=0;
 for(unsigned i=0;i<5;i++)walk(BTN_UP);
 walk(BTN_RIGHT);walk(BTN_UP);for(unsigned i=0;i<6;i++)walk(BTN_RIGHT);
 tick(BTN_UP,0);tick(BTN_B,BTN_B);assert(held_ball==1);
 walk(BTN_B|BTN_DOWN);walk(BTN_B|BTN_DOWN);tick(0,0);
 walk(BTN_LEFT);walk(BTN_UP);
 tick(BTN_RIGHT,0);tick(BTN_B,BTN_B);assert(held_ball==1);
 walk(BTN_B|BTN_LEFT);tick(0,0);assert(room_balls[1].cell_x==7 && room_balls[1].cell_y==3);
 walk(BTN_UP);walk(BTN_LEFT);walk(BTN_LEFT);walk(BTN_UP);
 assert(player_cell_x==4 && player_cell_y==1 && room_balls[0].cell_y==0);
 tick(BTN_B,BTN_B);assert(held_ball==0);charge_object();tick(BTN_B|BTN_DOWN,0);
 for(unsigned i=0;i<60;i++)tick(0,0);
 assert(room_balls[0].cell_x==4 && room_balls[0].cell_y==2);
 walk(BTN_LEFT);walk(BTN_DOWN);walk(BTN_RIGHT);
 /* The first approach pushes once; finish with ordinary pushes. */
 for(unsigned i=0;i<3;i++)walk(BTN_RIGHT);
 assert(player_cell_x==7 && player_cell_y==2 && room_balls[0].cell_x==8);
 dig();walk(BTN_RIGHT);walk(BTN_UP);tick(0,0);assert(quest_surrender==3);dig();
 for(unsigned i=0;i<4;i++)walk(BTN_DOWN);
 tick(0,0);assert(room13_door_open && !room_balls[0].active && !skipped_room && quest_surrender==3);dump();
 puts("PASS room 1-13: full backward-throw puzzle, handoff/return, active patrols, item route/hint, inventory states, Surrender cancellation/use and temporary bypass");
}

