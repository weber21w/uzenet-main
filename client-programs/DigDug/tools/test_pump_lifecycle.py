#!/usr/bin/env python3
"""Run the real pump branch and inflation pulse across the deflation deadline."""
from pathlib import Path
import re, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'digdug.c').read_text();header=(root/'dd_defines.h').read_text()
def block(start):
    brace=source.index('{',start);end=brace+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[brace:end]
pulse='static bool ApplyEnemyInflationPulse(uint8_t e)'+block(source.index('static bool ApplyEnemyInflationPulse(uint8_t e){'))
pump=block(source.index('if(p_state & PLAYER_PUMPING){'))
clock='static bool AdvancePumpInput(void)'+block(source.index('static bool AdvancePumpInput(void){'))
start=source.index('}else if(e_attrb[e] & 0b11)')
decrement=block(source.index('if(!draw_only){',start))
draw_start=source.rindex('if(stage){',start,source.index('uint8_t f = (stage',start))
draw=block(draw_start)
macros='\n'.join(line for line in header.splitlines() if re.match(r'#define (PLAYER_|ENEMY_|HARPOON_TARGET|SET_HARPOON_TARGET)',line))+'\n'
c=r'''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#define MAX_ENEMIES 8
#define ACTION_BTN 1
#define DIRECTIONAL_BTN 240
#define SFX_PUMP 0
#define SFX_POP 1
uint8_t p_last_dir,p_frame,p_ftime,p_harpoon_off,padState,p_pump_timer;
uint16_t p_state;
uint8_t e_state[8],e_attrb[8],e_frame[8];
uint8_t e_x[8],e_y[8],last_big;
unsigned pops;
void CancelEnemyAttack(uint8_t e){(void)e;}
void DDTriggerFx(uint8_t fx){pops+=fx==SFX_POP;}
uint16_t GetEnemyPopScore(uint8_t e){(void)e;return 40;}
bool EnemyFacesRight(uint8_t e){return (e_state[e]&128u)!=0;}
void DrawBigMetaSprite(uint8_t x,uint8_t y,uint8_t f){(void)x;(void)y;last_big=f;}
'''+macros+r'''
void CancelPlayerPump(void){SET_HARPOON_TARGET(255);p_state&=~(PLAYER_PUMPING|PLAYER_ATTACKING);p_frame=0;p_ftime=0;p_pump_timer=0;}
'''+pulse+clock+r'''
void Pump(void){if(p_state&PLAYER_PUMPING)'''+pump+r'''
}
void Deflate(uint8_t e){
    if((e_state[e]&ENEMY_POPPED)==ENEMY_POPPED)return;
    uint8_t ftime=e_attrb[e]>>2,stage=e_attrb[e]&3;
    if(!stage)return;
'''+decrement+r'''
}
void DrawInflated(uint8_t e,uint8_t stage){do'''+draw+r'''while(0);}
int main(void){
    for(uint8_t target=0;target<8;target++){
        for(uint8_t facing=0;facing<2;facing++)for(uint8_t stage=1;stage<=3;stage++){
            e_state[target]=facing?ENEMY_FACING_RIGHT:0;
            DrawInflated(target,stage);
            assert(last_big==(target>=4?6:0)+(facing?3:0)+(stage>1));
        }
        pops=0;e_state[target]=ENEMY_MOVE_LEFT;e_attrb[target]=0;
        SET_HARPOON_TARGET(target);ApplyEnemyInflationPulse(target);
        p_state=PLAYER_PUMPING|PLAYER_ATTACKING;p_frame=PLAYER_PUMP_DOWN_FRAME;p_ftime=1;p_pump_timer=0;padState=1;
        uint8_t times[3],count=0;
        for(uint8_t tick=1;tick<=85;tick++){
            uint8_t before=e_attrb[target]&3;
            Pump();
            if((e_attrb[target]&3)>before || (e_state[target]&ENEMY_POPPED)==ENEMY_POPPED){
                times[count++]=tick;
                if(count==3)break;
            }
            Deflate(target);
        }
        assert(count==3&&times[0]==24&&times[1]==48&&times[2]==72);
        assert(pops==1&&!(p_state&PLAYER_PUMPING)&&HARPOON_TARGET()==255);
        assert(e_frame[target]==40);
        /* A released hose still deflates and frees the player. */
        e_state[target]=ENEMY_MOVE_RIGHT;e_attrb[target]=0;
        SET_HARPOON_TARGET(target);ApplyEnemyInflationPulse(target);
        p_state=PLAYER_PUMPING;p_frame=4;p_ftime=1;p_pump_timer=0;padState=0;
        for(uint8_t tick=0;tick<35;tick++){Pump();Deflate(target);}
        assert(!(p_state&PLAYER_PUMPING)&&HARPOON_TARGET()==255);
        // A brief fresh tap arms PUMPCT even when released immediately.
        e_state[target]=ENEMY_MOVE_RIGHT;e_attrb[target]=0;SET_HARPOON_TARGET(target);ApplyEnemyInflationPulse(target);
        p_state=PLAYER_PUMPING|PLAYER_ATTACKING;p_frame=4;p_ftime=0;p_pump_timer=0;
        for(unsigned tick=0;tick<16;tick++){
            padState=tick==0;Pump();
            assert((e_attrb[target]&3)==(tick==15?2:1));
        }
        // Compare INPUT/PUMPCT to an independent instruction-order model
        // for held, released, tapped and irregular button sequences.
        for(unsigned seed=1;seed<64;seed++){
            unsigned rng=seed,hold=0,pending=0;
            p_state=PLAYER_PUMPING;p_ftime=p_pump_timer=0;
            for(unsigned tick=0;tick<240;tick++){
                rng=rng*1664525u+1013904223u;bool down=(rng>>29)&1,pulse_expected=false;
                if(!down)hold=0;
                else if(!hold){hold=1;if(!pending)pending=16;}
                else if(hold==24){hold=1;pulse_expected=true;}
                else hold++;
                if(pending&&!--pending){pulse_expected=true;hold=1;}
                padState=down;assert(AdvancePumpInput()==pulse_expected);
                assert(p_ftime==hold&&p_pump_timer==pending);
            }
        }
        /* A new hose hit continues a partially inflated creature rather than
           resetting its stage. Test every slot, facing and surviving stage. */
        for(uint8_t facing=0;facing<2;facing++)for(uint8_t stage=1;stage<=3;stage++){
            e_state[target]=ENEMY_MOVE_LEFT|(facing?ENEMY_FACING_RIGHT:0);
            e_attrb[target]=(7u<<2)|stage;e_frame[target]=19;pops=0;
            SET_HARPOON_TARGET(target);p_state=PLAYER_ATTACKING|PLAYER_PUMPING;
            p_ftime=p_pump_timer=0;
            bool popped=ApplyEnemyInflationPulse(target);
            assert(popped==(stage==3) && pops==(stage==3));
            assert(!!(e_state[target]&ENEMY_FACING_RIGHT)==facing);
            if(stage<3){
                assert((e_attrb[target]&3)==stage+1 && e_frame[target]==0);
                padState=16;Pump();
                assert(!(p_state&PLAYER_PUMPING)&&HARPOON_TARGET()==255);
                assert((e_attrb[target]&3)==stage+1);
            }else assert(HARPOON_TARGET()==255&&e_frame[target]==40);
        }
    }
}
'''
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'pump.c';exe=Path(folder)/'pump';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Pump lifecycle: PASS (all slots, 24-field held pulses, 16-field released taps, INPUT/PUMPCT sequences, pop/unlatch/deflation)')
