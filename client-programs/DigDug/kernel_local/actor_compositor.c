/* Stream native actors into packed RAM cells. A single four-byte scratch
 * descriptor feeds the existing assembly blitters; no display list is built. */
extern void BlitFreshAligned(uint8_t sprite,uint8_t ramTile,uint8_t bgTile);
extern volatile uint8_t sync_phase,sync_pulse,arcade_camera_y;
extern const uint8_t arcade_enemy_guard_cells[] PROGMEM;
extern uint8_t arcade_draw_closed;
extern void ArcadeDrawActors(void);
#ifdef DD_GAME_ASM_CRITICAL
extern void ArcadeBlitTile(uint8_t sx,uint16_t wy,uint8_t source,uint8_t flags);
#else
void __attribute__((optimize("O2"))) ArcadeBlitTile(uint8_t sx,uint16_t wy,uint8_t source,uint8_t flags){
    if(arcade_draw_closed)return;
    if(sync_phase && sync_pulse<=SYNC_HSYNC_PULSES-FIRST_RENDER_LINE+2u){arcade_draw_closed=1;return;}
    uint8_t top=arcade_camera_y<16u?16u:arcade_camera_y;
    uint16_t bottom=(uint16_t)arcade_camera_y+SCREEN_TILES_V*8u;
    if(sx>=SCREEN_TILES_H*8u || wy>=VRAM_TILES_V*8u || wy+8u<=top || wy>=bottom)return;
    uint8_t sy=wy,sprite=0;
    sprites[0].x=sx;sprites[0].y=sy;sprites[0].tileIndex=source;sprites[0].flags=flags;
    uint8_t dx=sx&7u,dy=sy&7u;
    uint8_t guard=(dx|dy)?4u:2u;
    if(dx&1u)guard=6;
    /* Measured current enemy atlas: two fresh cells, even movement,
     * bank0/no Y flip. Full restore/tail fits three scanlines. */
    if((dx || dy) && !(dx && dy) && !((dx|dy)&1u) &&
       !(flags&194u) && source>=80u && source<114u){
        uint8_t at=(source-80u)*2u+(!dx);
        guard=free_tile_index<=pgm_read_byte(arcade_enemy_guard_cells+at)?2u:3u;
    }
    if(sync_phase && sync_pulse<=SYNC_HSYNC_PULSES-FIRST_RENDER_LINE+guard)
        {arcade_draw_closed=1;return;} 
    uint8_t width=dx?2u:1u,height=dy?2u:1u;
    uint16_t position=(wy>>3)*VRAM_TILES_H+(sx>>3);
    if(!(dx|dy)){
        uint8_t *cell=&vram[position],tile=*cell;
        if(tile>=128u && free_tile_index<SPRITE_RAM_TILES_COUNT){
            uint8_t fresh=free_tile_index++;
            ram_tiles_restore[fresh].addr=cell;
            ram_tiles_restore[fresh].tileIndex=tile;
            BlitFreshAligned(sprite,fresh,tile-128u);
            *cell=fresh;
        }else if(tile<SPRITE_RAM_TILES_COUNT){
            BlitSpriteExtended(sprite,tile,0,0);
        }
        return;
    }
    for(uint8_t y=0;y<height;y++){
        uint16_t row_y=(wy&~7u)+(uint16_t)y*8u;
        if(row_y+8u<=top) {position+=VRAM_TILES_H;continue;}
        if(row_y>=bottom || row_y>=VRAM_TILES_V*8u) break;
        for(uint8_t x=0;x<width;x++){
            if((sx>>3)+x >= SCREEN_TILES_H) break;
            uint8_t *cell=&vram[position+x],tile=*cell;
            if(tile>=128u && free_tile_index<SPRITE_RAM_TILES_COUNT){
                tile=free_tile_index++;
                ram_tiles_restore[tile].addr=cell;
                ram_tiles_restore[tile].tileIndex=*cell;
                CopyTileToRam(*cell-128u,tile);
                *cell=tile;
            }
            if(tile<SPRITE_RAM_TILES_COUNT)
                BlitSpriteExtended(sprite,tile,((uint16_t)y<<8)|x,((uint16_t)dy<<8)|dx);
        }
        position+=VRAM_TILES_H;
    }
}
#endif
void ProcessSprites(void){
    free_tile_index=0;
    if(!spritesOn)return;
    arcade_draw_closed=0;
    ArcadeDrawActors();
    RestoreBackground();
}
