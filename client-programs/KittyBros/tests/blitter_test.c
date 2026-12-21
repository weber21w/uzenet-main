/* Pixel oracle for the production Mode 13 allocator and Joust pair-span path.
 * Host builds execute its C twin; AVR builds select the reused inline assembly. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../kitty_mode13/video.c"
uint8_t vram[30*26],ram_tiles[RAM_TILES_COUNT*32],palette[256];
struct BgRestoreStruct ram_tiles_restore[RAM_TILES_COUNT];
uintptr_t sprites_tile_banks[4];
static uint8_t source[32],original[32];
void CopyTileToRam(uint8_t rom,uint8_t ram) {
    assert(rom==0 && ram<RAM_TILES_COUNT);
    memcpy(ram_tiles+ram*32,original,32);
}
static uint8_t pixel(uint8_t pair,int x) { return x&1?pair>>4:pair&15; }
int main(void) {
    unsigned cases=0;
    sprites_tile_banks[0]=(uintptr_t)source;
    for(int seed=0;seed<16;seed++) {
        for(int i=0;i<32;i++) {
            source[i]=seed?(uint8_t)(i*37+seed*13):255;
            original[i]=PaletteStandardToExtendedTable[((i+seed)%15)|(((i*7+seed)%15)<<4)];
        }
        for(int flip=0;flip<4;flip++) for(int dy=0;dy<8;dy++) for(int dx=0;dx<8;dx++)
        for(int edgeY=0;edgeY<3;edgeY++) for(int edgeX=0;edgeX<3;edgeX++) {
            int x=(edgeX==0?8:edgeX==1?-8:232)+dx;
            int y=(edgeY==0?8:edgeY==1?-8:200)+dy;
            free_tile_index=0; memset(vram,128,sizeof(vram)); memset(ram_tiles,0xa5,sizeof(ram_tiles));
            BlitSprite((uint8_t)flip,0,x,y);
            assert(free_tile_index<=4);
            for(int slot=0;slot<free_tile_index;slot++) {
                int cell=(int)(ram_tiles_restore[slot].addr-vram);
                assert(cell>=0 && cell<(int)sizeof(vram));
                assert(ram_tiles_restore[slot].tileIndex==128);
                for(int py=0;py<8;py++) for(int px=0;px<8;px++) {
                    int gx=(cell%30)*8+px,gy=(cell/30)*8+py,sx=gx-x,sy=gy-y;
                    uint8_t want=pixel(PaletteExtendedToStandardTable[original[py*4+px/2]],px);
                    if(sx>=0 && sx<8 && sy>=0 && sy<8) {
                        if(flip&SPRITE_FLIP_X) sx=7-sx;
                        if(flip&SPRITE_FLIP_Y) sy=7-sy;
                        uint8_t color=pixel(source[sy*4+sx/2],sx);
                        if(color!=15) want=color;
                    }
                    uint8_t got=pixel(PaletteExtendedToStandardTable[ram_tiles[slot*32+py*4+px/2]],px);
                    if(got!=want) {
                        fprintf(stderr,"Mismatch seed=%d flip=%d xy=%d,%d cell=%d pixel=%d,%d got=%u want=%u\n",seed,flip,x,y,cell,px,py,got,want);
                        return 1;
                    }
                }
            }
            for(unsigned i=free_tile_index*32;i<sizeof(ram_tiles);i++) assert(ram_tiles[i]==0xa5);
            uint8_t used=free_tile_index;
            KittyRestoreScanout(); assert(free_tile_index==used);
            for(unsigned i=0;i<sizeof(vram);i++) assert(vram[i]==128);
            RestoreBackground(); assert(!free_tile_index);
            cases++;
        }
    }
    // Exhaustion clips optional cells and never touches storage beyond the pool.
    memset(vram,128,sizeof(vram)); memset(ram_tiles,0xa5,sizeof(ram_tiles));
    for(int i=0;i<RAM_TILES_COUNT-1;i++) {
        ram_tiles_restore[i].addr=&vram[779]; ram_tiles_restore[i].tileIndex=128;
    }
    free_tile_index=RAM_TILES_COUNT-1; BlitSprite(0,0,9,9);
    assert(free_tile_index==RAM_TILES_COUNT && vram[31]==RAM_TILES_COUNT-1);
    assert(vram[32]==128 && vram[61]==128 && vram[62]==128);
    for(int i=0;i<(RAM_TILES_COUNT-1)*32;i++) assert(ram_tiles[i]==0xa5);
    RestoreBackground();
    printf("PASS: %u production packed-blitter clipping/offset/flip/transparency cases, pool exhaustion and restoration\n",cases);
}
