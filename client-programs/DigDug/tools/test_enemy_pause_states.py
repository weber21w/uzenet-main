#!/usr/bin/env python3
"""Execute actual enemy death/score branches for paused and death redraws."""
from pathlib import Path
import subprocess
import tempfile
import re
root=Path(__file__).resolve().parents[1]
source=(root/'digdug.c').read_text()
start=source.index('if((e_state[e] & (ENEMY_SHOW_SCORE))')
end=source.index('}else if((e_state[e] & ENEMY_SQUISHED)',start)
branches=source[start:end]+'}'
context_start=source.index('bool freeze_states = draw_only;')
context=source[context_start:source.index('uint8_t draw_frame;',context_start)]
header=(root/'dd_defines.h').read_text()
macros='\n'.join(line for line in header.splitlines() if re.match(r'#define ENEMY_',line))
harness=r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define MAX_ENEMIES 8
#define PLAYER_DYING 512u
uint8_t e_state[8],e_attrb[8],e_frame[8],e_x[8],e_y[8];
uint16_t score;
void AddScore(uint16_t n){score+=n;}
void DrawEnemyScore(uint8_t e){(void)e;}
void DrawBigMetaSprite(uint8_t x,uint8_t y,uint8_t f){(void)x;(void)y;(void)f;}
'''+macros+r'''
bool EnemyFacesRight(uint8_t e){return e_state[e]&ENEMY_FACING_RIGHT;}
void Tick(bool explicit_redraw,bool player_dying){
    bool draw_only=explicit_redraw;
    uint16_t p_state=player_dying?PLAYER_DYING:0;
'''+context+r'''
    (void)draw_only;
    for(uint8_t e=0;e<8;e++){
        if(e_state[e]==ENEMY_DISABLED)continue;
'''+branches+r'''
    }
}
void Seed(void){
    memset(e_state,255,sizeof e_state);memset(e_attrb,0,sizeof e_attrb);memset(e_frame,0,sizeof e_frame);
    e_state[0]=ENEMY_POPPED;e_attrb[0]=(5<<2)|3;e_frame[0]=80;
    e_state[1]=ENEMY_SHOW_SCORE;e_attrb[1]=8<<2;e_frame[1]=40;score=0;
}
int main(void){
    for(uint8_t dying=0;dying<2;dying++){
        Seed();uint8_t states[8],attributes[8],frames[8];
        memcpy(states,e_state,8);memcpy(attributes,e_attrb,8);memcpy(frames,e_frame,8);
        for(uint8_t n=0;n<64;n++)Tick(true,dying);
        assert(!memcmp(states,e_state,8)&&!memcmp(attributes,e_attrb,8)&&!memcmp(frames,e_frame,8)&&score==0);
        for(uint8_t n=0;n<6;n++)Tick(false,dying);
        assert(score==80&&e_state[0]==ENEMY_SHOW_SCORE);
        for(uint8_t n=0;n<31;n++)Tick(false,dying);
        assert(score==80&&e_state[0]==ENEMY_DISABLED&&e_state[1]==ENEMY_DISABLED);
    }
    Seed();e_attrb[0]=3;e_attrb[1]=0;
    Tick(true,false);assert(score==0&&e_state[0]==ENEMY_POPPED&&e_state[1]==ENEMY_SHOW_SCORE);
    Tick(false,false);assert(score==80&&e_state[1]==ENEMY_DISABLED);
}
'''
assert source.index('bool freeze_states = draw_only;')<source.index('if(p_state & PLAYER_DYING)',source.index('bool freeze_states = draw_only;'))
assert 'if(!draw_only && atime == FYGAR_WARNING_FRAMES)' in source
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'pause.c'; exe=Path(folder)/'pause'
    path.write_text(harness)
    subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Enemy pause states: PASS (pop/score freeze, zero timers, resume awards once, player-death progression retained)')
