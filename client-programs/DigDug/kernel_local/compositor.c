/* Packed 4bpp tiles with priority-ordered descriptors and a per-source
 * deadline guard. Draw whatever enemy artwork fits; never reject a body
 * because its other tiles would exceed the RAM or time budget. */
extern void BlitFreshAligned(uint8_t sprite,uint8_t ramTile,uint8_t bgTile);
extern volatile uint8_t sync_phase, sync_pulse;
#ifdef DD_ARCADE_WORLD
extern volatile uint8_t arcade_camera_y;
#endif
#ifdef DD_GAME_BACKGROUND_ROCKS
extern const uint8_t arcade_enemy_guard_cells[] PROGMEM;
#endif
__attribute__((optimize("O2"))) void ProcessSprites(void){
    uint8_t limit = ram_tiles[RAM_TILES_COUNT*32u-1u];
    if(limit > MAX_SPRITES) limit = MAX_SPRITES;
    free_tile_index = 0;
    if(!spritesOn) return;
#ifdef DD_GAME_BACKGROUND_ROCKS
    /* Apply ROM overlays before any moving actor. Original ROM indices are
     * stored in descriptor flags and restored before the next logic frame. */
    for(uint8_t n=0;n<limit;n++)if(sprites[n].flags&128u){
        uint16_t y=sprites[n].y|((sprites[n].tileIndex&128u)?256u:0u);
        vram[(y>>3)*VRAM_TILES_H+(sprites[n].x>>3)]=128u|(sprites[n].tileIndex&127u);
    }
#endif
    for(uint8_t sprite=0;sprite<limit;sprite++){
#ifdef DD_GAME_BACKGROUND_ROCKS
        /* Bound the tail even when all remaining descriptors are offscreen.
         * One scanline is enough for the54-entry background restore. */
        if(sync_phase && sync_pulse<=SYNC_HSYNC_PULSES-FIRST_RENDER_LINE+2u)break;
#endif
#ifdef DD_GAME_BACKGROUND_ROCKS
        if(sprites[sprite].flags&128u)continue;
#endif
        uint8_t sx=sprites[sprite].x, sy=sprites[sprite].y;
#ifdef DD_ARCADE_WORLD
        /* Bit 3 carries world Y bit 8; the packed blitters ignore it. Their
         * fractional offsets still come from the ordinary low-byte Y. */
        uint16_t wy=sy | ((sprites[sprite].flags & 8u)?256u:0u);
        uint16_t bottom=(uint16_t)arcade_camera_y+SCREEN_TILES_V*8u;
        if(sx>=SCREEN_TILES_H*8u || wy>=VRAM_TILES_V*8u ||
           wy+8u<=arcade_camera_y || wy>=bottom) continue;
#else
        if(sx >= SCREEN_TILES_H*8u || sy >= SCREEN_TILES_V*8u) continue;
#endif
        uint8_t dx=sx&7u,dy=sy&7u;
        uint8_t guard=(dx|dy)?4u:2u;
#ifdef DD_GAME_BACKGROUND_ROCKS
        if(dx&1u)guard=6;
        /* Measured current enemy atlas: two fresh cells, even movement,
         * bank0/no Y flip. Full restore/tail fits three scanlines. */
        if((dx || dy) && !(dx && dy) && !((dx|dy)&1u) &&
           !(sprites[sprite].flags&194u) && sprites[sprite].tileIndex>=80u && sprites[sprite].tileIndex<114u){
            uint8_t at=(sprites[sprite].tileIndex-80u)*2u+(!dx);
            guard=free_tile_index<=pgm_read_byte(arcade_enemy_guard_cells+at)?2u:3u;
        }
#endif
        if(sync_phase && sync_pulse<=SYNC_HSYNC_PULSES-FIRST_RENDER_LINE+guard)
            break;
        uint8_t width=dx?2u:1u,height=dy?2u:1u;
#ifdef DD_ARCADE_WORLD
        uint16_t position=(wy>>3)*VRAM_TILES_H+(sx>>3);
#else
        uint16_t position=(uint16_t)(sy>>3)*VRAM_TILES_H+(sx>>3);
#endif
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
            continue;
        }
        for(uint8_t y=0;y<height;y++){
#ifdef DD_ARCADE_WORLD
            uint16_t row_y=(wy&~7u)+(uint16_t)y*8u;
            if(row_y+8u<=arcade_camera_y) {position+=VRAM_TILES_H;continue;}
            if(row_y>=bottom || row_y>=VRAM_TILES_V*8u) break;
#else
            if((sy>>3)+y >= SCREEN_TILES_V) break;
#endif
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
    RestoreBackground();
}

