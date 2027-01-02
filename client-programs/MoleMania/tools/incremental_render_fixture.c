static void verify_incremental_render(void){
 MoleVideoBegin();start_route_room(ROOM_BOSS_APPROACH,0,6);for(uint8_t i=0;i<32;++i)mole_sprites[i].x=160;
 MapSprite(0,room4_ball_sprite_map);MapSprite(4,muddy_health_4_map);
 MoveSprite(0,40,40,2,2);MoveSprite(4,44,44,2,2);MoleVideoSprites(1);MoleVideoPresent();dump();
 MoleVideoBegin();MoleVideoPresent();assert(!live_count);dump();
 for(uint8_t i=0;i<5;++i){MoleVideoBegin();MoveSprite(0,41+i,40,2,2);MoleVideoPresent();dump();}
 MoleVideoBegin();SetTile(5,5,pgm_read_byte(room15_hole_map));MoleVideoPresent();dump();
 MoleVideoBegin();MoleVideoSprites(0);MoleVideoPresent();dump();
 MoleVideoBegin();MoleVideoSprites(1);MoleVideoPresent();dump();
 MoleVideoBegin();MoveSprite(0,160,160,2,2);MoleVideoPresent();dump();
 for(uint8_t i=0;i<4;++i){MoleVideoBegin();mole_sprites[4].x=(i&1)?159:252;mole_sprites[4].y=(i&2)?143:252;MoleVideoPresent();dump();}
 MoleVideoBegin();MoleVideoScene((uint8_t)(uintptr_t)room10_map);MoleVideoPresent();dump();
 puts("PASS incremental compositor: unchanged frame, overlap order, background edit, visibility, clipped movement and scene change");
}
#ifndef MOLE_BASELINE_BUILD
/* A visible VS field changes a limited number of cells and finishes later. The
 * result must be the picture that an unlimited, hidden field draws at once. */
static void verify_cell_limit(void){
 static uint8_t whole[2][11520];static struct MoleSprite busy[2][32];
 MoleVs v;MoleVsInit(&v,1234);v.phase=VS_PLAY;
 for(uint8_t i=0;i<32;++i){
  busy[0][i]=(struct MoleSprite){160,160,0,0};
  /* Eleven pieces touch up to 44 cells; the cache holds 48. */
  busy[1][i]=i<11?(struct MoleSprite){3+(i&7)*19,27+(i>>3)*27,MOLE_QUEST_SPRITE_COUNT+i,i&3}:busy[0][i];
 }
 unsigned longest=0;
 for(uint8_t hidden=2;hidden--;)for(uint8_t round=0;round<4;++round){
  uint8_t set=round&1;unsigned fields=0;
  do{
   if(hidden)live_enabled=0;
   MoleVideoBegin();MoleVsDraw(&v,0);memcpy(mole_sprites,busy[set],sizeof(busy[0]));MoleVideoPresent();
   assert(!live_error && ++fields<32);
   if(!hidden)assert(live_count<=VS_FIELD_CELLS);
  }while(postponed);
  if(hidden){assert(fields==1);memcpy(whole[set],SHOWN,11520);if(round==3)assert(live_count>VS_FIELD_CELLS);}
  else{assert(!memcmp(whole[set],SHOWN,11520));if(fields>longest)longest=fields;}
 }
 assert(longest>1);
 printf("PASS VS cell limit: at most %u cells a field, %u fields for 11 pieces, same final picture\n",VS_FIELD_CELLS,longest);
}
#endif
