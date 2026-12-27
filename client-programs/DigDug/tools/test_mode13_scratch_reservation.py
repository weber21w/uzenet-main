#!/usr/bin/env python3
"""Execute the actual kernel compositor with a saturated tile allocation."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
kernel = (ROOT / 'kernel/videoMode13/videoMode13.c').resolve().read_text()
start = kernel.index('unsigned char i,bx,by,dx,dy,bt,x,y,tx=1,ty=1,wx,wy;')
body_start = kernel.index('{', kernel.index('void ProcessSprites()', start))
depth = 1
end = body_start + 1
while depth:
    depth += (kernel[end] == '{') - (kernel[end] == '}')
    end += 1
compositor = kernel[start:end]
harness = r'''
#include <assert.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>
#define MAX_SPRITES 64
#define RAM_TILES_COUNT 56
#define SCREEN_TILES_H 30
#define VRAM_TILES_H 30
#define VRAM_TILES_V 26
#define SCREEN_TILES_V 26
#define TILE_HEIGHT 8
#define TILE_WIDTH 8
#define SCROLLING 0
#ifndef EXTENDED_PALETTE
#define EXTENDED_PALETTE 1
#endif
unsigned char vram[780], ram_tiles[56*32], free_tile_index;
bool spritesOn = true;
struct { unsigned char x,y; } sprites[64];
struct { unsigned char *addr, tileIndex; } ram_tiles_restore[56];
void CopyTileToRam(unsigned char rom, unsigned char ram) {
    (void)rom;
    assert(ram < SPRITE_RAM_TILES_COUNT);
    memset(ram_tiles+ram*32, 0x11, 32);
}
void BlitSpriteExtended(unsigned char s,unsigned char t,unsigned int xy,unsigned int d) {
    (void)s; (void)xy; (void)d;
    assert(t < SPRITE_RAM_TILES_COUNT);
    memset(ram_tiles+t*32, 0x22, 32);
}
#define BlitSprite3bpp BlitSpriteExtended
void RestoreBackground(void) {
    for(unsigned char n=0;n<free_tile_index;n++)
        *ram_tiles_restore[n].addr=ram_tiles_restore[n].tileIndex;
}
'''
harness += compositor
harness += r'''
int main(void) {
    memset(vram, 128, sizeof vram);
    memset(ram_tiles, 0xa5, sizeof ram_tiles);
    for(unsigned char n=0;n<64;n++) {
        sprites[n].x=(n%30)*8;
        sprites[n].y=(n/30)*8;
    }
    ProcessSprites();
    assert(free_tile_index == SPRITE_RAM_TILES_COUNT);
    for(unsigned n=SPRITE_RAM_TILES_COUNT*32;n<sizeof ram_tiles;n++)
        assert(ram_tiles[n] == 0xa5);
    for(unsigned n=0;n<sizeof vram;n++) assert(vram[n] == 128);
    // Even an explicitly mapped reserved tile must not receive sprite writes.
    vram[0]=54;
    ProcessSprites();
    for(unsigned n=SPRITE_RAM_TILES_COUNT*32;n<sizeof ram_tiles;n++)
        assert(ram_tiles[n] == 0xa5);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    source = Path(tmp) / 'compositor.c'
    source.write_text(harness)
    for limit in (54, 56):
        for extended in (0, 1):
            exe = Path(tmp) / 'compositor'
            subprocess.run(['cc', '-std=c99', '-Wall', '-Wextra', '-Werror',
                            f'-DSPRITE_RAM_TILES_COUNT={limit}',
                            f'-DEXTENDED_PALETTE={extended}', str(source), '-o', str(exe)], check=True)
            subprocess.run([str(exe)], check=True)
print('Mode 13 compositor scratch protection: PASS (both palette paths, reserved/default limits)')

# Exercise the active local implementation, not just its stock predecessor.
local = harness.replace(compositor, (ROOT/'kernel_local/compositor.c').read_text())
local=local.replace('unsigned char x,y;', 'unsigned char x,y,tileIndex,flags;')
local='#define SYNC_HSYNC_PULSES 253\n#define FIRST_RENDER_LINE 26\n'+local
local=local.replace('bool spritesOn = true;', 'bool spritesOn = true;\nvolatile uint8_t sync_phase,sync_pulse;\nuint8_t clock_progress;')
local=local.replace('(void)s; (void)xy; (void)d;', '(void)s; (void)xy; (void)d;\n    if(clock_progress)sync_pulse--;')
local = local[:local.index('extern void BlitFreshAligned')] + '''
void BlitFreshAligned(uint8_t sprite,uint8_t ramTile,uint8_t bgTile) {
    CopyTileToRam(bgTile,ramTile);
    BlitSpriteExtended(sprite,ramTile,0,0);
}
''' + local[local.index('extern void BlitFreshAligned'):]
local = local[:local.index('int main(void)')] + r'''
int main(void) {
    memset(vram,128,sizeof vram);
    memset(ram_tiles,0xa5,sizeof ram_tiles);
    ram_tiles[sizeof ram_tiles-1]=64;
    ram_tiles[sizeof ram_tiles-28]=0;
    unsigned char scratch[64];
    memcpy(scratch,ram_tiles+54*32,64);
    for(unsigned char n=0;n<64;n++) {
        sprites[n].x=(n%30)*8;
        sprites[n].y=(n/30)*8;
    }
    ProcessSprites();
    assert(free_tile_index==54);
    assert(memcmp(scratch,ram_tiles+54*32,64)==0);
    ram_tiles[sizeof ram_tiles-1]=0;
    ProcessSprites();
    assert(free_tile_index==0);
    ram_tiles[sizeof ram_tiles-1]=1;
    sprites[0].x=239; sprites[0].y=207;
    ProcessSprites();
    assert(free_tile_index==1);
    assert(ram_tiles_restore[0].addr==vram+779);
    sprites[0].x=240;
    ProcessSprites();
    assert(free_tile_index==0);
    sprites[0].x=8;sprites[0].y=8;
    sync_phase=1;sync_pulse=227;
    ProcessSprites();assert(free_tile_index==0);
    sync_pulse=253;
    ProcessSprites();assert(free_tile_index==1);
    ram_tiles[sizeof ram_tiles-1]=2;clock_progress=1;sync_pulse=230;
    sprites[0].x=8;sprites[0].y=8;sprites[1].x=24;sprites[1].y=8;
    ProcessSprites();assert(free_tile_index==1&&sync_pulse==229);
    sync_pulse=233;sprites[0].x=9;sprites[0].y=9;
    ProcessSprites();assert(free_tile_index==4&&sync_pulse==229);
    // Keep the next enemy quadrant when only one RAM cell remains.
    clock_progress=0;sync_phase=0;ram_tiles[sizeof ram_tiles-1]=57;
    memset(sprites,0,sizeof sprites);
    for(unsigned n=0;n<53;n++){sprites[n].x=(n%30)*8;sprites[n].y=(n/30)*8;}
    for(unsigned n=0;n<4;n++){
        sprites[53+n].x=80+(n%2)*8;sprites[53+n].y=80+(n/2)*8;
    }
    ProcessSprites();assert(free_tile_index==54);
    assert(ram_tiles_restore[53].addr==vram+10*30+10);
    // At the time boundary draw the first quadrant, then stop safely.
    ram_tiles[sizeof ram_tiles-1]=4;sync_phase=1;sync_pulse=230;clock_progress=1;
    for(unsigned n=0;n<4;n++){
        sprites[n].x=80+(n%2)*8;sprites[n].y=80+(n/2)*8;
    }
    ProcessSprites();assert(free_tile_index==1&&sync_pulse==229);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    source=Path(tmp)/'local.c'
    source.write_text(local)
    exe=Path(tmp)/'local'
    subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',
                    '-DSPRITE_RAM_TILES_COUNT=54',str(source),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Active compositor: PASS (54-tile saturation, scratch, descriptor count, screen-edge clipping)')
