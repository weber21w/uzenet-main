/* Exercise the real B-button interaction, modal freeze and return to each room. */
static void verify_tutorial_signs(void) {
 static const uint8_t cases[][4]={
  {1,8,0,(uintptr_t)tutorial_sign_8_8_0_map},
  {1,3,4,(uintptr_t)tutorial_sign_8_3_4_map},
  {3,2,2,(uintptr_t)tutorial_sign_0_2_2_map},
  {3,7,6,(uintptr_t)tutorial_sign_0_7_6_map},
  {4,6,6,(uintptr_t)tutorial_sign_1_6_6_map},
  {5,2,0,(uintptr_t)tutorial_sign_5_2_0_map},
  {6,1,0,(uintptr_t)tutorial_sign_9_1_0_map},
  {6,5,0,(uintptr_t)tutorial_sign_9_5_0_map},
  {6,6,0,(uintptr_t)tutorial_sign_9_6_0_map},
  {6,7,0,(uintptr_t)tutorial_sign_9_7_0_map},
  {6,8,0,(uintptr_t)tutorial_sign_9_8_0_map},
  {8,6,3,(uintptr_t)tutorial_sign_14_6_3_map},
  {8,1,6,(uintptr_t)tutorial_sign_14_1_6_map},
  {9,7,1,(uintptr_t)tutorial_sign_15_7_1_map}
 };
 MoleVideoBegin();start_gameplay();MoleVideoPresent();
 for(unsigned i=0;i<sizeof(cases)/sizeof(cases[0]);i++){
  const uint8_t *c=cases[i];
  MoleVideoBegin();start_route_room(c[0],c[1],c[2]+1);MoleVideoPresent();
  facing_y=-1;invulnerable_tick=99;player_health=2;
  /* Wrong layer, facing, ongoing motion and holding an object cannot read. */
  underground=1;assert(!try_read_sign());underground=0;
  facing_y=1;assert(!try_read_sign());facing_y=-1;
  target_x++;assert(!try_read_sign());target_x=player_x;
  held_ball=0;assert(!try_read_sign());held_ball=BALL_NONE;
  player_action=ACTION_EMPTY_GRAB;assert(!try_read_sign());player_action=ACTION_NONE;
  uint8_t holes[sizeof(room_holes)],balls[sizeof(room_balls)],enemies[sizeof(room5_enemies)];
  memcpy(holes,room_holes,sizeof(holes));memcpy(balls,room_balls,sizeof(balls));memcpy(enemies,room5_enemies,sizeof(enemies));
  tick(BTN_B,BTN_B);assert(screen==SCREEN_SIGN && scene_id==c[3] && !visible);dump();
  for(unsigned t=0;t<120;t++)update_sign(0);
  assert(player_health==2 && invulnerable_tick==99);
  assert(!memcmp(holes,room_holes,sizeof(holes)) && !memcmp(balls,room_balls,sizeof(balls)) && !memcmp(enemies,room5_enemies,sizeof(enemies)));
  MoleVideoBegin();update_sign(i%3==0?BTN_A:i%3==1?BTN_B:BTN_START);MoleVideoPresent();dump();
  assert(screen==SCREEN_GAMEPLAY && visible && current_room==c[0]);
  assert(player_cell_x==c[1] && player_cell_y==c[2]+1 && !underground);
  assert(!memcmp(holes,room_holes,sizeof(holes)) && !memcmp(balls,room_balls,sizeof(balls)) && !memcmp(enemies,room5_enemies,sizeof(enemies)));
 }
 puts("PASS 14 tutorial boards: B interaction, correct original page, layer/action guards, modal freeze and A/B/Start return");
}
