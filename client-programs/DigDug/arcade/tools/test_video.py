#!/usr/bin/env python3
"""Run the actual world compositor with bounds instrumentation at every camera Y."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[2]
harness=r'''
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <assert.h>
#define DD_ARCADE_WORLD 1
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define SCREEN_TILES_H 28
#define SCREEN_TILES_V 25
#define VRAM_TILES_H 28
#define VRAM_TILES_V 36
#define RAM_TILES_COUNT 56
#define SPRITE_RAM_TILES_COUNT 56
#define MAX_SPRITES 64
#define SYNC_HSYNC_PULSES 253
#define FIRST_RENDER_LINE 26
uint8_t ram_tiles[1792],vram[1009],free_tile_index;
volatile uint8_t sync_phase,sync_pulse,arcade_camera_y;
bool spritesOn=true;
uint8_t arcade_draw_closed,input_count;
const uint8_t arcade_enemy_guard_cells[68]={0};
struct {uint8_t x,y,tileIndex,flags;} sprites[64];
struct {uint8_t* addr;uint8_t tileIndex;} ram_tiles_restore[56];
void CopyTileToRam(uint8_t source,uint8_t tile){assert(source<128&&tile<56);memset(ram_tiles+tile*32,0,32);}
void BlitSpriteExtended(uint8_t s,uint8_t tile,uint16_t ty_tx,uint16_t dy_dx){
    assert(s<64&&tile<56);assert((ty_tx&255)<2&&(ty_tx>>8)<2);
    assert((dy_dx&255)==(sprites[s].x&7));assert((dy_dx>>8)==(sprites[s].y&7));
}
void BlitFreshAligned(uint8_t s,uint8_t tile,uint8_t bg){CopyTileToRam(bg,tile);BlitSpriteExtended(s,tile,0,0);}
void RestoreBackground(void){for(unsigned n=0;n<free_tile_index;n++)*ram_tiles_restore[n].addr=ram_tiles_restore[n].tileIndex;}
'''+(root/'kernel_local/actor_compositor.c').read_text()+r'''
void ArcadeDrawActors(void){
    unsigned count=input_count;
    for(unsigned n=0;n<count;n++){
        unsigned y=sprites[n].y|((sprites[n].flags&8u)?256u:0u);
        ArcadeBlitTile(sprites[n].x,y,sprites[n].tileIndex,sprites[n].flags);
    }
}

int main(void){
    const unsigned xs[]={0,1,7,8,215,216,223};
    memset(ram_tiles,0xa5,sizeof ram_tiles);
    for(unsigned camera=0;camera<=80;camera++)for(unsigned wy=0;wy<296;wy++)for(unsigned k=0;k<7;k++){
        unsigned x=xs[k];arcade_camera_y=camera;
        memset(vram,128,sizeof vram);input_count=1;
        sprites[0].x=x;sprites[0].y=wy;sprites[0].tileIndex=10;sprites[0].flags=(wy&256)?8:0;
        ProcessSprites();unsigned expected[4],count=0;
        if(wy<288&&wy+8>camera&&wy<camera+200){
            for(unsigned ty=wy/8;ty<=(wy+7)/8&&ty<36;ty++)for(unsigned tx=x/8;tx<=(x+7)/8&&tx<28;tx++){
                if(ty*8+8<=camera||ty*8>=camera+200)continue;
                expected[count++]=ty*28+tx;
            }
        }
        assert(free_tile_index==count);
        for(unsigned n=0;n<count;n++)assert(ram_tiles_restore[n].addr==vram+expected[n]);

        for(unsigned n=0;n<1009;n++)assert(vram[n]==128);
    }
    // All56 cells are drawable; the source count is separate from RAM tiles.
    arcade_camera_y=80;input_count=64;
    for(unsigned n=0;n<64;n++){sprites[n].x=(n%14)*16;sprites[n].y=80+(n/14)*32;sprites[n].flags=0;}
    ProcessSprites();assert(free_tile_index==56);
}
'''
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'world.c';exe=Path(t)/'world';path.write_text(harness)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('World compositor: PASS (167,832 camera/coordinate cases, top/bottom/right clipping, Y bit 8, all 56 cells, native-state separation)')
