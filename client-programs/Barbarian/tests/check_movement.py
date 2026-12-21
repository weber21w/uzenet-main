"""Compare movement with the user-selected original Amiga remake source.

Run in WSL: python3 tests/check_movement.py
Original IFs and assignments are translated independently by amiga_source.py.
"""
from pathlib import Path
import re
import subprocess
import tempfile
from amiga_source import movement_oracle, jump_oracle
import sys

JUMP = '--jump' in sys.argv
CROUCH = '--crouch' in sys.argv

ROOT = Path(__file__).resolve().parents[1]
if JUMP or CROUCH:
    # These deadlines now come from the original executable, not the remake.
    subprocess.run([sys.executable,str(ROOT/'tests/check_rom_noncombat.py')],check=True)
    raise SystemExit(0)
header = (ROOT / 'Barbarian.h').read_text()
state = re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',
                  header, re.S).group(0)
driver = r'''
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef int8_t s8; typedef uint8_t u8; typedef int16_t s16;
typedef uint16_t u16; typedef int32_t s32;
#define BARB_NOINLINE __attribute__((noinline))
STATE
ORACLE
#include "barbarian_boxes.inc"
#include "barbarian_movement.inc"
#include "barbarian_jump.inc"
#include "barbarian_logic_context.h"
#include "barbarian_crouch.inc"
static u8 Crouch(BarbarianState *g,s8 *jump,s16 time,s16 *ref,u8 b){
    s8 j=b?g->joueurB:g->joueurA;
    u8 handled=*jump==0 && j>=26 && j<=31;
    BarbarianLogicContext ctx={time,b?g->reftemps:*ref,b?*ref:g->reftempsB,*jump};
    BarbarianHandleCrouch(g,&ctx,b);
    *ref=b?ctx.refB:ctx.refA;*jump=ctx.jump;return handled;
}
static u8 CrouchA(BarbarianState *g,s8 *jump,s16 time,s16 *ref){return Crouch(g,jump,time,ref,0);}
static u8 CrouchB(BarbarianState *g,s8 *jump,s16 time,s16 *ref){return Crouch(g,jump,time,ref,1);}
static u8 JumpA(BarbarianState *g,s8 *jump,s16 time,s16 *ref){
    u8 handled=*jump==0 && (g->joueurA==24||g->joueurA==25);
    BarbarianHandleJump(g,jump,time,ref,0);return handled;
}
static u8 JumpB(BarbarianState *g,s8 *jump,s16 time,s16 *ref){
    u8 handled=*jump==0 && (g->joueurB==24||g->joueurB==25);
    BarbarianHandleJump(g,jump,time,ref,1);return handled;
}
int main(void){
    static const s16 times[]={-100,0,1,2,3,8,9,10,13,14,17,18,19,26,27,28,30,31,35,36,37,40,41,45,46,50,51,52,100,30000};
    static const s8 positions[]={-120,-4,0,6,20,39,120};
    uint32_t count=0;
    for(int player=0;player<2;player++)
    for(int j=-1;j<=86;j++)
    for(int flags=0;flags<64;flags++)
    for(unsigned t=0;t<sizeof(times)/sizeof(*times);t++)
    for(unsigned p=0;p<sizeof(positions)/sizeof(*positions);p++){
        BarbarianState a,b;
        memset(&a,0x35,sizeof a);
        a.joueurA=a.joueurB=j;
        a.xA=a.xB=positions[p];
        a.attaqueA=a.attaqueB=!!(flags&1);
        a.demo=!!(flags&2);a.entree=!!(flags&4);
        a.entreesorcier=!!(flags&8);a.sortieA=a.sortieB=!!(flags&16);
        a.partie=p&1?1:2;
        a.reftemps=positions[p];a.reftempsB=-positions[p];
        b=a;
        s8 ga=flags&32?26:0,gb=ga;
        s16 ra=0,rb=0;
        u8 ar=player?ReferenceMoveB(&a,&ga,times[t],&ra):ReferenceMoveA(&a,&ga,times[t],&ra);
        u8 br=player?BarbarianHandleMoveB(&b,&gb,times[t],&rb):BarbarianHandleMoveA(&b,&gb,times[t],&rb);
        if(ar!=br||ga!=gb||ra!=rb||memcmp(&a,&b,sizeof a)){
            fprintf(stderr,"Mismatch: player=%d state=%d flags=%d time=%d x=%d\n",
                    player,j,flags,times[t],positions[p]);
            return 1;
        }
        count++;
    }
    printf("PASS: %lu CASE_KIND cases against original source statements\n",(unsigned long)count);
    return 0;
}
'''.replace('STATE', state).replace('ORACLE', jump_oracle(CROUCH) if JUMP or CROUCH else movement_oracle())
if JUMP or CROUCH:
    name = 'Crouch' if CROUCH else 'Jump'
    driver = driver.replace('BarbarianHandleMoveA(&b', name+'A(&b').replace('BarbarianHandleMoveB(&b', name+'B(&b')
driver = driver.replace('CASE_KIND', 'crouch/rise' if CROUCH else 'jump' if JUMP else 'movement')
with tempfile.TemporaryDirectory(prefix='barbarian-movement-') as tmp:
    source = Path(tmp) / 'movement.c'
    binary = Path(tmp) / 'movement'
    source.write_text(driver)
    subprocess.run(['gcc', '-std=c99', '-Wall', '-Wextra', '-Werror', '-Wno-unused-function', '-O2',
                    '-fsigned-char', '-I', str(ROOT), str(source), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
