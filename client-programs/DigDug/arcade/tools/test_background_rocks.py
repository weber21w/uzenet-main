#!/usr/bin/env python3
"""Check actual rock submission/compositor pixels and reversible terrain overlays."""
from pathlib import Path
import json,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from validate_graphics_contract import asm_symbol_values,array_values
from validate_mode13_blitter import EXT_TO_STD
from blitter_runner import fast_to_standard
meta=json.loads((root/'arcade/generated/game-assets.json').read_text())
bg=asm_symbol_values(root/'arcade/generated/game_tiles.s','arcade_game_tiles')
actors=fast_to_standard(asm_symbol_values(root/'arcade/generated/game_sprite_assets.s','sprite_tiles'),EXT_TO_STD)
frames=array_values(root/'arcade/generated/game_sprite_frames.inc','sprite_frames')
# Every changed bank slot was an identical, same-native-code depth duplicate.
old=asm_symbol_values(root/'arcade/game-128k/evidence-iter94/sources/arcade/generated/game_tiles.s','arcade_game_tiles')
slots=meta['stationary_rock_background_slots'];assert len(slots)==len(set(slots))==16
for slot in slots:assert old[slot*32:(slot+1)*32]==old[(slot%20)*32:(slot%20+1)*32]
surface_slots={d*20+i for d in range(4) for i in (13,15,16,17,18)}
for slot in set(range(128))-set(slots)-surface_slots-{90,91,92,93}:assert old[slot*32:(slot+1)*32]==bg[slot*32:(slot+1)*32]
# Existing font glyphs exactly match the transparent status sprites on black.
bonus=fast_to_standard(asm_symbol_values(root/'arcade/generated/game_sprite_assets.s','bonus_sprite_tiles'),EXT_TO_STD)
text_base=int((root/'arcade/generated/game_assets.inc').read_text().split('#define ARCADE_TEXT_BASE ')[1].split('u')[0])
for n,letter in enumerate((0,3,4,6,12,14,17,21,24)):
 for source,background in zip(bonus[(text_base+n)*32:(text_base+n+1)*32],bg[(96+letter)*32:(97+letter)*32]):
  opaque=(0 if source&15==15 else source&15)|((0 if source>>4==15 else source>>4)<<4)
  assert EXT_TO_STD[background]==opaque
def array(name,values):return 'static const uint8_t '+name+'[]={'+','.join(map(str,values))+'};\n'
# Keep the frozen overlay/pixel oracle checked independently of the direct renderer.
game=(root/'arcade/game-128k/evidence-iter95/sources/arcade/game.c').read_text();functions=game[game.index('static void TileSprite('):game.index('static void Actor(')]
c=r'''
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define PROGMEM
#define ARCADE_TEXT_BASE 44u
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define DD_ARCADE_WORLD 1
#define DD_GAME_BACKGROUND_ROCKS 1
#define SCREEN_TILES_H 28
#define SCREEN_TILES_V 25
#define VRAM_TILES_H 28
#define VRAM_TILES_V 36
#define RAM_TILES_COUNT 56
#define SPRITE_RAM_TILES_COUNT 54
#define MAX_SPRITES 64
#define SYNC_HSYNC_PULSES 253
#define FIRST_RENDER_LINE 26
uint8_t ram_tiles[1792],vram[1009],free_tile_index;
#define sprite_count ram_tiles[1791]
volatile uint8_t sync_phase,sync_pulse,arcade_camera_y;
bool spritesOn=true;
struct {uint8_t x,y,tileIndex,flags;} sprites[64];
struct {uint8_t *addr;uint8_t tileIndex;} ram_tiles_restore[54];
'''+array('background', [EXT_TO_STD[v] for v in bg])+array('actors',actors)+array('sprite_frames',frames)+array('arcade_rock_background_tiles',slots)+array('arcade_enemy_guard_cells',json.loads((root/'arcade/generated/enemy-fragment-bounds.json').read_text())['max_existing_ram_cells'])+functions+r'''
void CopyTileToRam(uint8_t source,uint8_t tile){assert(source<128&&tile<54);memcpy(ram_tiles+tile*32,background+source*32,32);}
void BlitSpriteExtended(uint8_t s,uint8_t t,uint16_t ty_tx,uint16_t dy_dx){
    assert(s<64&&t<54);uint8_t *dest=ram_tiles+t*32;
    unsigned tx=ty_tx&255,ty=ty_tx>>8,dx=dy_dx&255,dy=dy_dx>>8;
    for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++){
        int sx=(int)(tx*8+x)-dx,sy=(int)(ty*8+y)-dy;
        if(sx<0||sx>=8||sy<0||sy>=8)continue;
        uint8_t v=actors[sprites[s].tileIndex*32+sy*4+sx/2];v=(v>>(4*(sx&1)))&15;
        if(v!=15){uint8_t *p=dest+y*4+x/2;*p=(*p&~(15u<<(4*(x&1))))|(v<<(4*(x&1)));}
    }
}
void BlitFreshAligned(uint8_t s,uint8_t tile,uint8_t bg){CopyTileToRam(bg,tile);BlitSpriteExtended(s,tile,0,0);}
void RestoreBackground(void){for(unsigned n=0;n<free_tile_index;n++)*ram_tiles_restore[n].addr=ram_tiles_restore[n].tileIndex;}
'''+(root/'kernel_local/compositor.c').read_text()+r'''
static uint8_t actual(unsigned x,unsigned y){
    unsigned cell=(y/8)*28+x/8;const uint8_t *p=background+(vram[cell]-128u)*32;
    for(unsigned n=0;n<free_tile_index;n++)if(ram_tiles_restore[n].addr==vram+cell)p=ram_tiles+n*32;
    return (p[(y&7)*4+(x&7)/2]>>(4*(x&1)))&15;
}
int main(void){
    unsigned cases=0;
    for(unsigned stationary=0;stationary<2;stationary++)for(unsigned b=0;b<80;b++)for(unsigned frame=100;frame<104;frame++)for(unsigned y=32;y<=264;y+=8){
        uint8_t original[1009];memset(vram,128+b,sizeof vram);memcpy(original,vram,sizeof vram);
        sprite_count=0;free_tile_index=0;DrawRock(16,y,frame,stationary);
        assert(!memcmp(vram,original,sizeof vram));unsigned count=0;for(unsigned q=0;q<4;q++)count+=sprite_frames[frame*4+q]!=255;assert(sprite_count==count);
        arcade_camera_y=y<80?0:80;ProcessSprites();
        if(stationary && frame==100 && b%20==14)assert(free_tile_index==0);
        for(unsigned py=0;py<16;py++)for(unsigned px=0;px<16;px++){
            unsigned wy=y+py;if(wy>=(unsigned)arcade_camera_y+200u)continue;
            unsigned q=(py/8)*2+px/8,at=sprite_frames[frame*4+q]*32+(py&7)*4+(px&7)/2;
            uint8_t expected=sprite_frames[frame*4+q]==255?15:(actors[at]>>(4*(px&1)))&15;
            if(expected==15)expected=(background[b*32+(py&7)*4+(px&7)/2]>>(4*(px&1)))&15;
            assert(actual(16+px,wy)==expected);
        }
        RestoreSceneTiles();assert(!memcmp(vram,original,sizeof vram));cases++;
    }
    // A later moving actor must compose onto ROM rock pixels; restoration
    // returns to soil after the dynamic restore followed by scene restore.
    memset(vram,142,sizeof vram);sprite_count=0;DrawRock(16,80,100,1);TileSprite(16,80,sprite_frames[65*4],0);
    arcade_camera_y=0;ProcessSprites();assert(free_tile_index==1);RestoreSceneTiles();
    for(unsigned n=0;n<1008;n++)assert(vram[n]==142);
    // Moving rocks keep the original foreground order over the player.
    memset(vram,142,sizeof vram);sprite_count=0;TileSprite(16,80,sprite_frames[65*4],0);DrawRock(16,80,100,0);ProcessSprites();
    for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++){
        uint8_t rock=(actors[sprite_frames[100*4]*32+y*4+x/2]>>(4*(x&1)))&15;
        if(rock!=15)assert(actual(16+x,80+y)==rock);
    }
    printf("Background rocks PASS: %u full pixel/restoration cases, all soil/tunnel backgrounds, four rock frames, Y bit8, overlap, 16 reused slots\n",cases);
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';e=Path(d)/'test';p.write_text(c)
 subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',str(p),'-o',str(e)],check=True)
 subprocess.run([str(e)],check=True)

# Compare the active direct renderer against that independently frozen scene builder.
if __name__=='__main__':
 import runpy
 runpy.run_path(str(root/'arcade/tools/test_direct_actors.py'),run_name='__main__')
