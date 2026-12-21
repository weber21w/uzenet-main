"""Check compact full passes against source-corrected, uncompressed C.

Run under WSL: python3 tests/check_logic.py
Original source statements independently replace all fighter-state expectations.
Input/AI/collision actions still use the frozen translation; this is not a
full-game fidelity oracle.
"""
from pathlib import Path
import re
import subprocess
import tempfile
import json
from amiga_source import correct_jump_reference, correct_attack_reference, correct_intro_reference
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from amiga_timings import restore_timings
from amiga_ending import restore_ending
from amiga_round import restore_rom_round_timer
from amiga_rom_attacks import restore_rom_attack_timings
from amiga_rom_gameplay import restore_rom_gameplay
from amiga_contacts import restore_contacts
from rom_noncombat_reference import use_rom_noncombat_helpers
header = (ROOT / 'Barbarian.h').read_text()
state = re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;', header, re.S)[0]
spi='--spi' in sys.argv
if spi:state=state.replace('typedef struct{','typedef struct __attribute__((packed)){',1)
sfx = '\n'.join(re.findall(r'^#define BARB_SFX_.*$', header, re.M))
prefix = r'''
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int8_t s8; typedef uint8_t u8; typedef int16_t s16;
typedef uint16_t u16; typedef int32_t s32;
#define BARB_NOINLINE __attribute__((noinline))
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
static u16 read_word(const void *p){const u8 *b=p;return b[0]|((u16)b[1]<<8);}
#define pgm_read_word(p) read_word(p)
STATE
SFX
typedef struct {s8 channel; u8 sample; s8 loops;} Sound;
static Sound events[128];
static unsigned event_count;
static void BarbarianMixPlayChannel(s8 c,u8 s,s8 l){
    if(event_count==128) abort();
    events[event_count++]=(Sound){c,s,l};
}
static void BarbarianMixHaltChannel(s8 c){BarbarianMixPlayChannel(c,255,0);}
static u16 BarbarianRand(BarbarianState *g){
    u16 x=g->randSeed;if(!x)x=1;
    x^=(u16)(x<<7);x^=(u16)(x>>9);x^=(u16)(x<<8);
    g->randSeed=x;return x&0x7fff;
}
#include "barbarian_movement.inc"
#include "barbarian_sound_sequences.inc"
#include "barbarian_scoring.inc"
#include "barbarian_boxes.inc"
#include "barbarian_contacts.inc"
#include "barbarian_jump.inc"
#include "barbarian_timeline.inc"
#include "barbarian_ending.inc"
#include "barbarian_crouch.inc"
#include "barbarian_ai.inc"
'''.replace('STATE', state).replace('SFX\n', sfx + '\n')

if spi:
    manifest=json.loads((ROOT/'data/spi-timelines.json').read_text())
    blob=(ROOT/'data/BARB-SPR.DAT').read_bytes()[manifest['pose_bytes']:]
    hook='''
#define BARB_SPI_TIMELINES 1
#define BARB_RUNTIME_BASE 0
#define BARB_SPIVRAM_SPRITES 0
#define BARB_SPR_DATA_SIZE 0
static const unsigned char spiPrograms[]={@BYTES@};
static void BarbarianSpiReadBytes(uint32_t a,u8 *p,u8 n){
 if(a+n>sizeof spiPrograms)abort();memcpy(p,spiPrograms+a,n);
}
'''.replace('@BYTES@',','.join(map(str,blob)))
    prefix=prefix.replace('#include "barbarian_timeline.inc"',hook+'\n#include "barbarian_timeline.inc"')
wrappers = []
for name, part in [('Pre', 'pre_a'), ('A', 'post_a_pre_b'), ('B', 'post_b')]:
    for version in ['Before', 'After']:
        include = (f'tests/reference/logic_{part}.inc' if version == 'Before'
                   else f'barbarian_logic_{part}.inc')
        expected = correct_intro_reference(correct_attack_reference(correct_jump_reference(restore_timings((ROOT / include).read_text())[0]))) if version == 'Before' else None
        if version=='Before':expected=restore_ending(part,expected)
        wrappers.append(f'''
static void {version}{name}(BarbarianState *g){{
    s8 GOTOU=g->GOTOU;
    s16 temps=g->temps,reftemps=g->reftemps,reftempsB=g->reftempsB;
#include "barbarian_logic_macros_begin.inc"
#include "{include}"
#include "barbarian_logic_macros_end.inc"
    g->GOTOU=GOTOU;g->temps=temps;g->reftemps=reftemps;g->reftempsB=reftempsB;
}}
''')
        if version == 'Before':
            # Intentional ROM-derived clock reset supersedes the remake's 60.
            expected=restore_rom_round_timer(expected)
            expected=use_rom_noncombat_helpers(restore_contacts(restore_rom_gameplay(restore_rom_attack_timings(expected))))
            wrappers[-1] = wrappers[-1].replace(f'#include "{include}"', expected)
        if version in ('Before','After'):
            wrappers[-1] = wrappers[-1].replace(
                's8 GOTOU=g->GOTOU;\n    s16 temps=g->temps,reftemps=g->reftemps,reftempsB=g->reftempsB;',
                '''BarbarianLogicContext ctx={g->temps,g->reftemps,g->reftempsB,g->GOTOU};
#define GOTOU ctx.jump
#define temps ctx.time
#define reftemps ctx.refA
#define reftempsB ctx.refB''').replace(
                'g->GOTOU=GOTOU;g->temps=temps;g->reftemps=reftemps;g->reftempsB=reftempsB;',
                'g->GOTOU=ctx.jump;g->temps=ctx.time;g->reftemps=ctx.refA;g->reftempsB=ctx.refB;')

driver = r'''
static uint32_t rng=0xabc123;
static uint32_t random_value(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
typedef void (*Pass)(BarbarianState *);
static Pass before[]={BeforePre,BeforeA,BeforeB};
static Pass after[]={AfterPre,AfterA,AfterB};
static unsigned long cases;
static void compare(BarbarianState initial,int which,int index){
    BarbarianState a=initial,b=initial;
    Sound saved[128];
    event_count=0;before[which](&a);
    unsigned saved_count=event_count;
    memcpy(saved,events,saved_count*sizeof(Sound));
    event_count=0;after[which](&b);
    if(memcmp(&a,&b,sizeof a)||saved_count!=event_count||
            memcmp(saved,events,saved_count*sizeof(Sound))){
        fprintf(stderr,"Mismatch pass=%d case=%d states=%d/%d time=%d refs=%d/%d jump=%d\n",
                which,index,initial.joueurA,initial.joueurB,initial.temps,initial.reftemps,initial.reftempsB,initial.GOTOU);
        for(unsigned k=0;k<sizeof a;k++)if(((u8 *)&a)[k]!=((u8 *)&b)[k])
            fprintf(stderr,"byte %u: %u != %u\n",k,((u8 *)&a)[k],((u8 *)&b)[k]);
        exit(1);
    }
    cases++;
}
int main(void){
    /* Every animation state, every timer boundary through the longest
     * timeline, both facings, attack inputs, and entry/exit/demo gates. */
    for(int player=0;player<2;player++)
    for(int j=0;j<=86;j++)
    for(int t=-2;t<=310;t++)
    for(int flags=0;flags<32;flags++){
        BarbarianState g;
        memset(&g,0,sizeof g);
        g.randSeed=1234;g.temps=100+t;g.reftemps=g.reftempsB=100;
        g.joueurA=player?48:j;g.joueurB=player?j:48;
        g.xA=12;g.xB=21;g.yMA=g.yMB=18;g.yGA=g.yGB=20;
        g.vieA=g.vieB=12;g.sens=flags&1?6:9;
        g.attaqueA=g.attaqueB=!!(flags&2);g.demo=!!(flags&4);
        g.entree=g.entreesorcier=g.sortieA=g.sortieB=!!(flags&8);
        g.partie=flags&16?1:2;
        compare(g,player?2:1,(j*313+t)*32+flags);
    }
    for(int i=0;i<300000;i++){
        BarbarianState g;
        memset(&g,0,sizeof g);
        RANDOM_FIELDS
        g.GOTOU=i%5?0:(s8)(random_value()%34);
        g.joueurA=random_value()%87;g.joueurB=random_value()%87;
        g.temps=(s16)(random_value()%30000)-15000;
        g.reftemps=g.temps-(s16)(random_value()%400)+2;
        g.reftempsB=g.temps-(s16)(random_value()%400)+2;
        g.scoreA=g.scoreB=10000;
        for(int p=0;p<3;p++)compare(g,p,i);
    }
    printf("PASS: %lu complete logic passes; state and ordered sound events match\n",cases);
}
'''
# Initialize declared fields, leaving padding deterministic for byte comparison.
fields = re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;', state)
driver = driver.replace('RANDOM_FIELDS', '\n'.join(
    f'g.{name}=' + ('(i&1?(s8)random_value():(s8)(random_value()%90));' if kind == 's8'
                  else '(random_value()%90);') for kind, name in fields))
with tempfile.TemporaryDirectory(prefix='barbarian-logic-') as tmp:
    source = Path(tmp) / 'logic.c'
    binary = Path(tmp) / 'logic'
    source.write_text(prefix + '\n'.join(wrappers) + driver)
    subprocess.run(['gcc', '-std=gnu99', '-Wall', '-Wextra', '-Wno-unused-parameter',
                    '-Wno-unused-variable', '-O2', '-fsigned-char', '-I', str(ROOT),
                    str(source), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
