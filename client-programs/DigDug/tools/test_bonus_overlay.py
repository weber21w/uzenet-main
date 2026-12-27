#!/usr/bin/env python3
"""Check all vegetable pixels plus actual timer/collection/draw C functions."""
from pathlib import Path
import re
import subprocess
import tempfile
from mode13_sprite_atlas import read_indexed_png, TRANSPARENT_RGB, COLOR_ALIASES
from validate_graphics_contract import asm_symbol_values
from blit_codec import decode

root=Path(__file__).resolve().parents[1]
g=root/'data/graphics'
pixels=read_indexed_png(g/'ddsprites.png')[2]
palette=read_indexed_png(g/'ddpalette.png')[2]
indices={rgb:n for n,rgb in enumerate(palette)}
bank=decode(asm_symbol_values(g/'generated_assets.S','bonus_sprite_tiles'))
for kind in range(11):
    for q in range(4):
        actual=[]
        for pair in bank[(kind*4+q)*32:(kind*4+q+1)*32]: actual.extend((pair&15,pair>>4))
        expected=[]
        for y in range(8):
            for x in range(8):
                rgb=pixels[(1048+kind*16+(q//2)*8+y)*16+(q%2)*8+x]
                expected.append(indices[rgb] if rgb in indices else 15 if rgb==TRANSPARENT_RGB else COLOR_ALIASES[rgb])
        assert actual==expected,(kind,q)

source=(root/'digdug.c').read_text()
def function(name):
    start=source.index('void '+name+'(){')
    brace=source.index('{',start); end=brace+1; depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}'); end+=1
    return source[start:end]
draw=function('DrawBonus')
assert all(call not in draw for call in ('SetTile(', 'DDSetVram(', 'DrawMetaTile', 'DDPrint'))
header=(root/'dd_defines.h').read_text()
macros='\n'.join(line for line in header.splitlines() if re.match(r'#define (BONUS_|SET_BONUS_|ROCKS_FELL)',line))
table=source[source.index('static const uint8_t bonus_score_by_type'):source.index('void SpawnBonus(){')]
harness=r'''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define BONUS_SPRITE_TILE_COUNT 44u
#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define SFX_GRAB_BONUS 1
uint8_t r_fell,p_round,p_x,p_y;
uint16_t p_bonus_timer,score;
struct {uint8_t x,y,t,f;} sprites[4];
uint8_t used;
void SetSprite(uint8_t x,uint8_t y,uint8_t t,uint8_t f){
    assert(used<4); sprites[used].x=x;sprites[used].y=y;sprites[used].t=t;sprites[used++].f=f;
}
void AddScore(uint16_t s){score+=s;}
void DDTriggerFx(uint8_t fx){assert(fx==1);}
'''+macros+'\n'+table+'\n'+function('SpawnBonus')+'\n'+function('UpdateBonus')+'\n'+draw+r'''
int main(void){
    const uint8_t rounds[]={0,1,2,3,4,6,8,10,12,14,16};
    const uint16_t points[]={400,600,800,1000,2000,3000,4000,5000,6000,7000,8000};
    for(uint8_t kind=0;kind<11;kind++){
        p_bonus_timer=0;r_fell=2;p_round=rounds[kind];p_x=p_y=0;score=0;
        SpawnBonus();assert(BONUS_TYPE()==kind && BONUS_STATE()==BONUS_STATE_WAITING);
        for(uint8_t n=0;n<28;n++)UpdateBonus();
        assert(BONUS_STATE()==BONUS_STATE_WAITING && BONUS_TIMER()==0);
        UpdateBonus();assert(BONUS_STATE()==BONUS_STATE_ACTIVE && BONUS_TIMER()==356);
        used=0;DrawBonus();assert(used==4);
        for(uint8_t q=0;q<4;q++){
            assert(sprites[q].x==80+(q&1)*8 && sprites[q].y==96+(q>>1)*8);
            assert(sprites[q].t==kind*4+q && sprites[q].f==64);
        }
        p_x=80;p_y=96;UpdateBonus();assert(BONUS_STATE()==BONUS_STATE_SCORE && BONUS_TIMER()==48);
        assert(score==points[kind]/10);
        used=0;DrawBonus();
        uint16_t shown=0,multiplier=1;
        for(uint8_t q=0;q<used;q++){
            assert(sprites[q].x==104-q*8 && sprites[q].y==104 && sprites[q].f==0);
            shown+=sprites[q].t*multiplier;multiplier*=10;
        }
        assert(shown==points[kind] && used==(points[kind]<1000?3:4));
        for(uint8_t n=0;n<48;n++)UpdateBonus();
        assert(BONUS_STATE()==BONUS_STATE_SCORE);UpdateBonus();assert(BONUS_STATE()==BONUS_STATE_DONE);
        p_bonus_timer=(BONUS_STATE_ACTIVE<<9)|1;p_x=p_y=0;
        UpdateBonus();assert(BONUS_STATE()==BONUS_STATE_ACTIVE);UpdateBonus();assert(BONUS_STATE()==BONUS_STATE_DONE);
    }
}
'''
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'bonus.c'; exe=Path(folder)/'bonus'
    path.write_text(harness)
    subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Bonus overlay: PASS (11 pixel-accurate vegetables; timers, collection, scores, expiration; no terrain writes)')
