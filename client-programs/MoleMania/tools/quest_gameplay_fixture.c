/* Host gameplay regressions, linked into the actual game/SPI backend fixture. */
static void verify_quest_gameplay(void) {
 MoleVideoBegin();start_gameplay();MoleVideoPresent();
 /* All eight direction/layer combinations change artwork while moving;
  * stationary frames remain stable independently of the previous phase. */
 for(unsigned layer=0;layer<2;layer++)for(unsigned direction=0;direction<4;direction++){
  underground=layer;facing_y=direction==0?-1:direction==1?1:0;facing=direction==2?-1:1;
  player_x=48;target_x=64;player_y=target_y=76;player_action=ACTION_NONE;
  uint8_t seen[4][8];
  for(unsigned phase=0;phase<4;phase++){
   motion_tick=phase*8;update_player_frame();
   assert(player_frame==PLAYER_DIRECTIONAL);
   for(unsigned i=0;i<4;i++){seen[phase][i*2]=sprites[i].tileIndex;seen[phase][i*2+1]=sprites[i].flags;}
   MoleVideoBegin();position_player();MoleVideoPresent();dump();
  }
  unsigned changed=0;for(unsigned i=1;i<4;i++)changed|=memcmp(seen[0],seen[i],8)!=0;
  assert(changed);
  target_x=player_x;update_player_frame();
  uint8_t idle[16];memcpy(idle,sprites,16);motion_tick=255;update_player_frame();
  assert(!memcmp(idle,sprites,16));
 }
 MoleVideoBegin();start_gameplay();MoleVideoPresent();
 walk(BTN_LEFT);assert(player_cell_x==4 && player_cell_y==5);
 tick(BTN_UP,0);assert(facing_y==-1 && player_cell_y==5); /* blocked by plaque */
 uint8_t holes[sizeof(room_holes)],balls[sizeof(room_balls)],enemies[sizeof(room5_enemies)];
 memcpy(holes,room_holes,sizeof(holes));memcpy(balls,room_balls,sizeof(balls));memcpy(enemies,room5_enemies,sizeof(enemies));
 uint8_t health=player_health,px=player_x;int16_t py=player_y;
 invulnerable_tick=42;
 tick(BTN_B,BTN_B);assert(screen==SCREEN_SIGN && !visible && scene_id==(uintptr_t)quest_welcome_map);dump();
 assert(invulnerable_tick==42);
 for(unsigned i=0;i<120;i++)update_sign(0);
 assert(!memcmp(holes,room_holes,sizeof(holes)) && !memcmp(balls,room_balls,sizeof(balls)) && !memcmp(enemies,room5_enemies,sizeof(enemies)));
 assert(player_health==health && player_x==px && player_y==py && invulnerable_tick==42);
 MoleVideoBegin();update_sign(BTN_B);MoleVideoPresent();dump();
 assert(screen==SCREEN_GAMEPLAY && visible && current_room==ROOM_FIRST && !underground);
 /* Wrong facing, moving, held object, an active action and the underground
  * layer must not open a plaque. */
 facing_y=0;facing=1;assert(!try_read_sign());facing_y=-1;
 target_x++;assert(!try_read_sign());target_x=player_x;
 held_ball=0;assert(!try_read_sign());held_ball=BALL_NONE;
 player_action=ACTION_EMPTY_GRAB;assert(!try_read_sign());player_action=ACTION_NONE;
 underground=1;assert(!try_read_sign());underground=0;
 /* The upper sign has its own original page and restores the same room. */
 player_cell_x=3;player_cell_y=3;player_x=target_x=48;player_y=target_y=44;
 invulnerable_tick=0;update_player_frame();position_player();
 MoleVideoBegin();assert(try_read_sign());MoleVideoPresent();dump();
 assert(scene_id==(uintptr_t)quest_kangaroon_map);
 MoleVideoBegin();update_sign(BTN_A);MoleVideoPresent();dump();assert(screen==SCREEN_GAMEPLAY && visible);
 start_room2();assert(!try_read_sign());
 printf("PASS Quest: eight directional animation cycles, both first-room signs, modal state preservation and interaction guards\n");
}
