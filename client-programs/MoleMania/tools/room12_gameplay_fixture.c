/* Actual room 1-12 puzzle, driven through normal native gameplay inputs. */
static void release_and_grab(void){tick(0,0);tick(BTN_B,BTN_B);assert(held_ball==0);}
static void charge_object(void){for(unsigned i=0;i<BALL_CHARGE_TICKS;i++)tick(BTN_B,0);}
static void verify_room12(void){
 MoleVideoBegin();start_gameplay();room11_door_open=1;start_route_room(ROOM_HEART_GROVE,0,5);MoleVideoPresent();
 tick(BTN_LEFT,0);assert(current_room==ROOM_RECOVERY_GROVE && player_cell_x==9 && player_cell_y==5);dump();
 assert(room_ball_count()==5 && room_enemy_count()==3);
 assert(room_fixed_ball_hole(1,1) && room_fixed_ball_hole(8,2) && room_fixed_ball_hole(2,7));
 assert(!room_fixed_ball_hole(1,3) && !room_fixed_ball_hole(1,6)); /* Moro route markers */
 assert(below_cell_is_solid(4,3));
 /* Patrol art and collision are exercised by the real AVR replay separately. */
 for(unsigned i=0;i<3;i++)room5_enemies[i].alive=0;
 walk(BTN_LEFT);dig();walk(BTN_UP);
 for(unsigned i=0;i<7;i++)walk(BTN_LEFT);
 for(unsigned i=0;i<3;i++)walk(BTN_UP);
 dig();for(unsigned i=0;i<6;i++)walk(BTN_DOWN);for(unsigned i=0;i<6;i++)walk(BTN_RIGHT);
 assert(player_cell_x==7 && player_cell_y==7 && !underground);
 tick(BTN_RIGHT,0);tick(BTN_B,BTN_B);assert(held_ball==0);
 walk(BTN_B|BTN_LEFT);walk(BTN_B|BTN_LEFT);release_and_grab();
 walk(BTN_B|BTN_LEFT);walk(BTN_B|BTN_LEFT);release_and_grab();walk(BTN_B|BTN_LEFT);
 assert(player_cell_x==2 && room_balls[0].cell_x==3);
 charge_object();tick(BTN_B|BTN_LEFT,0);for(unsigned i=0;i<60;i++)tick(0,0);
 assert(room_balls[0].active && room_balls[0].cell_x==1 && room_balls[0].cell_y==7);dump();
 dig();walk(BTN_LEFT);for(unsigned i=0;i<6;i++)walk(BTN_UP);dig();for(unsigned i=0;i<5;i++)walk(BTN_DOWN);
 tick(BTN_DOWN,0);tick(BTN_B,BTN_B);assert(held_ball==0);
 walk(BTN_B|BTN_UP);walk(BTN_B|BTN_UP);release_and_grab();
 walk(BTN_B|BTN_UP);walk(BTN_B|BTN_UP);release_and_grab();walk(BTN_B|BTN_UP);
 assert(player_cell_x==1 && player_cell_y==1 && room_balls[0].cell_y==2);
 charge_object();tick(BTN_B|BTN_UP,0);for(unsigned i=0;i<60;i++)tick(0,0);
 assert(room12_door_open && !room_balls[0].active && !room_static_solid(1,0));dump();
 /* Reach the buried item through the original tunnel corridor. */
 dig();for(unsigned i=0;i<4;i++)walk(BTN_RIGHT);walk(BTN_DOWN);walk(BTN_DOWN);walk(BTN_LEFT);tick(0,0);
 assert(underground && player_cell_x==4 && player_cell_y==3 && quest_recovery==3);dump();
 tick(BTN_UP,0);tick(BTN_B,BTN_B);assert(screen==SCREEN_SIGN && scene_id==(uintptr_t)room12_recovery_hint_map);dump();
 MoleVideoBegin();update_sign(BTN_B);MoleVideoPresent();assert(underground && screen==SCREEN_GAMEPLAY);
 player_health=1;
 MoleVideoBegin();pause_gameplay();MoleVideoPresent();dump();
 MoleVideoBegin();update_pause(BTN_UP);MoleVideoPresent();dump();
 MoleVideoBegin();update_pause(BTN_A);MoleVideoPresent();dump();assert(screen==SCREEN_RECOVERY && quest_recovery==3);
 MoleVideoBegin();update_recovery(BTN_RIGHT);MoleVideoPresent();dump();
 MoleVideoBegin();update_recovery(BTN_A);MoleVideoPresent();assert(screen==SCREEN_PAUSE && quest_recovery==3 && player_health==1);
 MoleVideoBegin();update_pause(BTN_A);update_recovery(BTN_B);MoleVideoPresent();assert(screen==SCREEN_PAUSE && quest_recovery==3);
 MoleVideoBegin();update_pause(BTN_A);update_recovery(BTN_A);MoleVideoPresent();dump();
 assert(screen==SCREEN_GAMEPLAY && quest_recovery==1 && player_health==PLAYER_MAX_HEALTH && underground);
 /* Neither leaving nor dying respawns an already collected Recovery item. */
 MoleVideoBegin();start_room12();MoleVideoPresent();
 tick(BTN_RIGHT,0);assert(current_room==ROOM_HEART_GROVE);tick(BTN_LEFT,0);assert(current_room==ROOM_RECOVERY_GROVE && room12_door_open && quest_recovery==1);
 MoleVideoBegin();reset_room5_after_death();MoleVideoPresent();assert(current_room==ROOM_RECOVERY_GROVE && !room12_door_open && quest_recovery==1);dump();
 /* Cabbage rewards count across rooms: every fifth unique cabbage, not
  * each room's final cabbage. */
 quest_cabbages=4;player_health=1;room12_collected_cabbages=0;add_room_hole(5,4);
 room_balls[1].cell_x=5;room_balls[1].cell_y=4;room_balls[1].pixel_x=80;room_balls[1].pixel_y=64;
 begin_ball_motion(1,5,4,BALL_MOTION_PUSH_PULL);tick(0,0);
 assert(quest_cabbages==5 && player_health==2 && room12_collected_cabbages==1);
 MoleVideoBegin();start_room12();MoleVideoPresent();assert(!room_balls[1].active && quest_cabbages==5);
 for(unsigned menu=0;menu<3;menu++) {
  quest_recovery=menu<2?3:1;pause_choice=menu==1;quest_cabbages=20;
  MoleVideoBegin();draw_pause();MoleVideoPresent();dump();
  assert(MoleVideoGetTile(5,9)==pgm_read_byte(room12_menu_digits+menu*11+2));
  assert(MoleVideoGetTile(6,9)==pgm_read_byte(room12_menu_digits+menu*11));
 }
 printf("PASS room 1-12: full backward-throw puzzle, door/return path, Recovery pickup/hint/confirmation, persistence and cross-room cabbage reward\n");
}
