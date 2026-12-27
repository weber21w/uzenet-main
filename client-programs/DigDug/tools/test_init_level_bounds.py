#!/usr/bin/env python3
"""Execute level initialization for all rounds, checking every VRAM write and rock slot."""
from pathlib import Path
import re,subprocess,tempfile
from validate_graphics_contract import array_values
root=Path(__file__).resolve().parents[1]
source=(root/'digdug.c').read_text()
def function(name):
    match=re.search(r'^(?:static )?void '+name+r'\([^\n]*\)\{',source,re.M);assert match,name
    brace=source.index('{',match.start());end=brace+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[match.start():end]
data=array_values(root/'data/roundmaps.inc','map_data')
tiles=array_values(root/'data/graphics/maps/tilemaps.inc','meta_tile_maps')
assert len(data)==16*26
c=r'''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define VRAM_TILES_H 30
#define MAP_WIDTH 12
#define MAP_HEIGHT 12
#define MAP_X_OFF 0
#define MAP_Y_OFF 2
#define MAP_STORED_SIZE 26
#define FIRST_DIRT_TILE 5
#define DD_VRAM_ROM_TILE(t) ((t)|128u)
#define GAME_GAMEPLAY_FONT_ACTIVE 4
#define GAME_ATTRACT_MODE 32
#define PLAYER_DIED_THIS_ROUND 1024
#define PLAYER_P1_INTRO_DONE 8192
#define PLAYER_CHECK_ROCKS 16384
uint8_t vram[780],game_tiles[1],game_palette[15],gameState,p_round,r_fell;
uint16_t p_state,p_bonus_timer;
unsigned rocks,rock_x[5],rock_y[5],spawns[2],restores;
void FadeOut(uint8_t n,bool wait){assert(!n&&!wait);}
void FadeIn(uint8_t n,bool wait){assert(!n&&!wait);}
void SetTileTable(void*p){assert(p==game_tiles);}
void SetPalette(void*p,unsigned n){assert(p==game_palette&&n==15);}
void SetFontTilesIndex(uint8_t n){assert(!n);}
void DDClearVram(void){memset(vram,128,sizeof vram);}
void DrawSidePanel(void){}
void DrawFlowers(void){}
void PopLevelState(void){restores++;}
void SetTile(uint8_t x,uint8_t y,uint8_t t){assert(x<30&&y<26&&t<128);vram[y*30+x]=t|128u;}
uint8_t GetTile(uint8_t x,uint8_t y){assert(x<30&&y<26);return vram[y*30+x]&127u;}
void InitEnemy(uint8_t x,uint8_t y,uint8_t type){
    assert(x<24&&y>=2&&y<26&&type>=1&&type<=2);spawns[type-1]++;
}
'''
for name,values in [('map_data',data),('meta_tile_maps',tiles)]:
    c+='const uint8_t '+name+'[]={'+','.join(map(str,values))+'};\n'
c+=function('DrawMetaTileCell')
c+=function('DrawMetaTileMap')
c+=function('DrawMetaTileMapOffset').replace('void DrawMetaTileMapOffset(', 'void RealDrawMetaTileMapOffset(',1)
c+=r'''
void DrawMetaTileMapOffset(uint8_t x,uint8_t y,uint8_t t,uint8_t o){
    if(t==8){assert(rocks<5);rock_x[rocks]=x;rock_y[rocks++]=y;}
    RealDrawMetaTileMapOffset(x,y,t,o);
}
'''+function('CarveTunnel')+function('InitLevel')+r'''
int main(void){
    for(unsigned round=0;round<256;round++)for(unsigned mode=0;mode<8;mode++){
        p_round=round;p_state=((mode&1)?PLAYER_P1_INTRO_DONE:0)|((mode&2)?PLAYER_DIED_THIS_ROUND:0);
        gameState=(mode&4)?GAME_ATTRACT_MODE:0;r_fell=99;p_bonus_timer=65535;
        rocks=restores=spawns[0]=spawns[1]=0;
        InitLevel();
        unsigned effective=round<12?round:12+(round%4),expected=0;
        for(unsigned slot=0;slot<5;slot++){
            unsigned position=map_data[effective*26+21+slot];
            if(position==255)continue;
            assert(rock_x[expected]==(position%12)*2&&rock_y[expected]==2+(position/12)*2);
            expected++;
        }
        assert(rocks==expected&&restores==!!(mode&2));
        assert(!r_fell&&!p_bonus_timer&&(p_state&PLAYER_CHECK_ROCKS));
        assert(gameState&GAME_GAMEPLAY_FONT_ACTIVE);
        assert(spawns[0]<=4&&spawns[1]<=4&&spawns[0]+spawns[1]>=4);
    }
}
'''
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'level.c';exe=Path(folder)/'level';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Level initialization: PASS (256 round values x 8 modes, every VRAM write in bounds, exact rock slots)')
