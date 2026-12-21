static void bonus_tick(uint16_t pad,uint16_t pressed){MoleVideoBegin();update_bonus(pad,pressed);MoleVideoPresent();assert(!live_error);}
static void verify_room14(void){
 MoleVideoBegin();start_gameplay();start_route_room(ROOM_SURRENDER_GROVE,4,0);MoleVideoPresent();
 tick(BTN_UP,0);assert(current_room==ROOM_BONUS_ENTRANCE && player_cell_x==4 && player_cell_y==8);dump();
 assert(room_enemy_count()==0 && room_ball_count()==2 && room_fixed_ball_hole(8,1) && room_fixed_ball_hole(8,7));
 walk(BTN_UP);tick(BTN_UP,0);tick(BTN_B,BTN_B);assert(screen==SCREEN_SIGN);dump();
 MoleVideoBegin();update_sign(BTN_B);MoleVideoPresent();
 dig();walk(BTN_UP);walk(BTN_UP);dig();walk(BTN_UP);walk(BTN_UP);
 assert(player_cell_x==4 && player_cell_y==3 && !underground);
 tick(BTN_LEFT,0);tick(BTN_B,BTN_B);assert(held_ball==0);
 charge_object();tick(BTN_B|BTN_RIGHT,0);for(unsigned i=0;i<60;i++)tick(0,0);
 assert(room14_door_open && !room_balls[0].active && !room_static_solid(6,3));dump();
 /* Reach the perimeter cabbage, pull it toward the eastern fixed hole,
  * then flip it over the player's cell into that hole. */
 for(unsigned i=0;i<3;i++)walk(BTN_RIGHT);walk(BTN_UP);walk(BTN_UP);
 for(unsigned i=0;i<5;i++)walk(BTN_LEFT);
 assert(player_cell_x==2 && player_cell_y==1);tick(BTN_LEFT,0);tick(BTN_B,BTN_B);assert(held_ball==1);
 for(unsigned i=0;i<5;i++){
  if(i && !(i%2)){tick(0,0);tick(BTN_B,BTN_B);assert(held_ball==1);}
  walk(BTN_B|BTN_RIGHT);
 }
 charge_object();tick(BTN_B|BTN_RIGHT,0);for(unsigned i=0;i<60;i++)tick(0,0);
 assert(room14_collected_cabbages==1 && quest_cabbages==1 && !room_balls[1].active);dump();
 walk(BTN_DOWN);walk(BTN_DOWN);for(unsigned i=0;i<3;i++)walk(BTN_LEFT);walk(BTN_DOWN);
 assert(player_cell_x==4 && player_cell_y==4);
 tick(BTN_A,BTN_A);assert(screen==SCREEN_BONUS_RULES);dump();
 bonus_tick(BTN_B,BTN_B);assert(screen==SCREEN_GAMEPLAY && current_room==ROOM_BONUS_ENTRANCE && room14_door_open);
 tick(BTN_A,BTN_A);bonus_tick(BTN_A,BTN_A);
 assert(screen==SCREEN_BONUS && vs.phase==VS_PLAY && vs.stage==15 && vs.seconds==60 && vs.under);dump();
 for(unsigned i=0;i<60;i++)bonus_tick(BTN_LEFT,0);dump();
 bonus_tick(BTN_A,BTN_A);bonus_tick(0,0);dump();
 /* Finish the real timer from one second remaining; preserve the room. */
 vs.seconds=1;vs.subsecond=59;bonus_tick(0,0);assert(vs.phase==VS_TURN && !quest_bonus_won);dump();
 bonus_tick(BTN_A,BTN_A);assert(screen==SCREEN_GAMEPLAY && room14_door_open && room14_collected_cabbages==1);dump();
 tick(BTN_A,BTN_A);bonus_tick(BTN_A,BTN_A);
 /* Isolate the final scored cabbage to verify the win/return/award path. */
 for(unsigned i=0;i<7;i++)vs.cabbage[i].state=VS_SCORED;
 vs.score[0]=7;vs.cabbage[7].state=VS_ROLL;vs.cabbage[7].x=64;vs.cabbage[7].y=0;vs.cabbage[7].dir=VS_UP;
 bonus_tick(0,0);assert(vs.score[0]==8 && vs.phase==VS_TURN && quest_bonus_won);dump();
 bonus_tick(BTN_A,BTN_A);assert(screen==SCREEN_GAMEPLAY && quest_bonus_won);
 MoleVideoBegin();pause_gameplay();MoleVideoPresent();dump();
 assert(MoleVideoGetTile(9,9)==pgm_read_byte(room12_menu_digits+22+2));
 assert(MoleVideoGetTile(10,9)==pgm_read_byte(room12_menu_digits+22));
 MoleVideoBegin();resume_gameplay();MoleVideoPresent();
 walk(BTN_DOWN);dig();walk(BTN_DOWN);walk(BTN_DOWN);dig();walk(BTN_DOWN);tick(BTN_DOWN,0);
 assert(current_room==ROOM_SURRENDER_GROVE && player_cell_x==4 && player_cell_y==0 && quest_bonus_won);
 tick(BTN_UP,0);assert(current_room==ROOM_BONUS_ENTRANCE && room14_door_open && !room_balls[1].active);
 MoleVideoBegin();reset_room5_after_death();MoleVideoPresent();assert(!room14_door_open && room14_collected_cabbages==1 && quest_bonus_won);
 MoleVideoBegin();start_gameplay();MoleVideoPresent();assert(!quest_bonus_won);
 puts("PASS room 1-14: complete stone/cabbage puzzle, sign, tunnels, bonus entry/cancel, timed loss, isolated final-cabbage win, persistence and return path");
}
