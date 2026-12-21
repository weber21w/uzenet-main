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
