#!/usr/bin/env python3
"""Differential test: native C sequencer versus actual local dd1.7 on Z80Ex."""
from pathlib import Path
import subprocess,tempfile,argparse
parser=argparse.ArgumentParser();parser.add_argument('--compact',action='store_true');args=parser.parse_args()
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
prefix=arcade/'default/test_tools/unpack/usr'
assert (prefix/'include/z80ex/z80ex.h').exists(), 'Install libz80ex-dev, or unpack its Ubuntu package under arcade/default/test_tools/unpack'
test=r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <z80ex/z80ex.h>
#include "sound_driver.h"
static uint8_t memory[65536];
static uint32_t applied_frequency[3];
static uint8_t applied_wave[3],applied_volume[3],applied_calls;
void NamcoSetVoice(uint8_t c,uint32_t f,uint8_t w,uint8_t v){
    assert(c<3);applied_frequency[c]=f;applied_wave[c]=w;applied_volume[c]=v;applied_calls++;
}
static uint8_t rd(Z80EX_CONTEXT*c,uint16_t a,int m,void*u){(void)c;(void)m;(void)u;return memory[a];}
static void wr(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)u;memory[a]=(a>=0x6800&&a<0x6820)?v&15:v;}
static uint8_t pr(Z80EX_CONTEXT*c,uint16_t a,void*u){(void)c;(void)a;(void)u;return 255;}
static void pw(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)a;(void)v;(void)u;}
static uint8_t ir(Z80EX_CONTEXT*c,void*u){(void)c;(void)u;return 255;}
static unsigned rng=1;
static unsigned random32(void){rng=rng*1664525u+1013904223u;return rng;}
static void compare_apply(const uint8_t *registers){
    applied_calls=0;ArcadeSoundApply();assert(applied_calls==3);
    for(unsigned c=0;c<3;c++){
        uint32_t frequency=0;
        for(unsigned n=0;n<4;n++)frequency|=(uint32_t)(registers[c*5+n]&15u)<<(4+n*4);
        assert(applied_frequency[c]==frequency);
        assert(applied_wave[c]==registers[15+c]);
        assert(applied_volume[c]==registers[c*5+4]);
    }
}
int main(int argc,char**argv){
    assert(argc==2);uint8_t rom[4096];FILE*f=fopen(argv[1],"rb");assert(f);assert(fread(rom,1,4096,f)==4096);fclose(f);
    Z80EX_CONTEXT*cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);unsigned calls=0;
    for(unsigned scenario=0;scenario<85;scenario++){
        memset(memory,0,sizeof memory);memcpy(memory,rom,4096);z80ex_reset(cpu);ArcadeSoundInit();
        for(unsigned i=0;i<188;i++)memory[0x9a80+i]=ArcadeSoundHostRead(0x9a80+i);
        for(unsigned tick=0;tick<400;tick++){
            if(scenario<21){
                if(tick==0 || (scenario==17 && tick<240)){memory[0x9a80+scenario]=1;ArcadeSoundRequest(scenario);}
            }else{
                if(tick==137){memset(memory+0x9a80,0,32);ArcadeSoundClearRequests();}
                if((random32()>>24)<42){unsigned id=(random32()>>24)%21;memory[0x9a80+id]=1;ArcadeSoundRequest(id);}
                if((random32()>>24)<6){uint8_t v=(random32()>>24)&7;memory[0x9b33]=v;ArcadeSoundHostWrite(0x9b33,v);}
                arcade_sound_game_flags=((random32()>>24)<20)?1:0;
                arcade_sound_player_flags=((random32()>>24)<20)?(random32()>>24)&160:0;
                arcade_sound_mode=((random32()>>24)<12)?2:0;
                arcade_sound_dips=((random32()>>24)<20)?16:0;
            }
            /* Port-only busy history must not affect the native sequencer. */
            arcade_sound_mode=(arcade_sound_mode&~ARCADE_SOUND_GAMEOVER_PENDING)|
                              ((tick&1u)?ARCADE_SOUND_GAMEOVER_PENDING:0u);
            memory[0x8646]=arcade_sound_game_flags;memory[0x8401]=arcade_sound_player_flags;
            memory[0x8657]=arcade_sound_mode&~ARCADE_SOUND_GAMEOVER_PENDING;memory[0x87cf]=arcade_sound_dips;
            memory[0x8b7e]=255;memory[0x8b7f]=255;
            z80ex_set_reg(cpu,regPC,0x66);z80ex_set_reg(cpu,regSP,0x8b7e);
            unsigned instructions=0;
            while(z80ex_get_reg(cpu,regPC)!=0xffff){assert(instructions++<100000);z80ex_step(cpu);}
            ArcadeSoundTick();
            assert(!!(arcade_sound_mode&ARCADE_SOUND_GAMEOVER_PENDING)==!!(tick&1u));
            for(unsigned id=0;id<21;id++)assert(memory[0x9a80+id]==ArcadeSoundPending(id));
            for(unsigned i=0;i<188;i++)if(memory[0x9a80+i]!=ArcadeSoundHostRead(0x9a80+i)){
                fprintf(stderr,"scenario %u tick %u address %04x Z80 %02x C %02x\n",scenario,tick,0x9a80+i,memory[0x9a80+i],ArcadeSoundHostRead(0x9a80+i));return 1;
            }
            for(unsigned i=0;i<16;i++)assert(memory[0x6810+i]==(ArcadeSoundHostRead(0x9b20+i)&15));
            for(unsigned i=0;i<3;i++)assert(memory[0x6805+i*5]==(ArcadeSoundHostRead(0x9b30+i)&15));
            compare_apply(memory+0x9b21);
            calls++;
        }
    }
    /* Every four-nibble combination on every voice, with noisy high bits
     * and independent wave/volume bytes, also checks compact SRAM mapping. */
    for(unsigned pattern=0;pattern<65536;pattern++){
        uint8_t registers[18];
        for(unsigned n=0;n<18;n++)registers[n]=random32()>>24;
        for(unsigned c=0;c<3;c++)for(unsigned n=0;n<4;n++)
            registers[c*5+n]=(registers[c*5+n]&240u)|((pattern>>(n*4))&15u);
        for(unsigned n=0;n<18;n++)ArcadeSoundHostWrite(0x9b21u+n,registers[n]);
        compare_apply(registers);
    }
    z80ex_destroy(cpu);printf("Original sound driver: PASS (%u native C / actual Z80 ticks, all 21 IDs, randomized overlap/priorities/flags, full 188-byte state and WSG output; applied voices plus 65536 exhaustive register patterns)\n",calls);
}
'''
with tempfile.TemporaryDirectory() as t:
    c=Path(t)/'oracle.c';exe=Path(t)/'oracle';c.write_text(test)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined','-DDD_SOUND_HOST',
                    *(['-DDD_SOUND_COMPACT'] if args.compact else []),'-I'+str(arcade),'-I'+str(prefix/'include'),str(c),str(arcade/'sound_driver.c'),
                    '-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade/dd1.7')],check=True)
