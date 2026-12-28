#!/usr/bin/env python3
"""Execute native CPU0 Game Over code and check port timing and word glyphs."""
from pathlib import Path
import hashlib
import json
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[2]
ARCADE=ROOT/'arcade'
C=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <z80ex/z80ex.h>
#include "game_core.h"
uint8_t vram[1008],arcade_game_state[54];
static uint8_t memory[65536],cpu0[16384];
static Z80EX_CONTEXT *cpu;
static unsigned starts,calls,checks;
void ArcadeLifeSound(uint8_t id){assert(id==3);starts++;}
static uint8_t rd(Z80EX_CONTEXT*c,uint16_t a,int m,void*u){(void)c;(void)m;(void)u;return memory[a];}
static void wr(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)u;if(a>=0x4000)memory[a]=v;}
static uint8_t pr(Z80EX_CONTEXT*c,uint16_t a,void*u){(void)c;(void)a;(void)u;return 255;}
static void pw(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)a;(void)v;(void)u;}
static uint8_t ir(Z80EX_CONTEXT*c,void*u){(void)c;(void)u;return 255;}
static void run(void){
    z80ex_set_reg(cpu,regPC,0x08b0);z80ex_set_reg(cpu,regSP,0x8b7e);
    unsigned n=0;while(z80ex_get_reg(cpu,regPC)!=0x0a27){assert(n++<10000);z80ex_step(cpu);}calls++;
}
static void reset(void){
    memset(memory,0,sizeof memory);memcpy(memory,cpu0,sizeof cpu0);
    memset(arcade_game_state,0,54);memset(arcade_life,0,4);starts=0;
    memory[0x8400]=0xf8;memory[0x8401]=arcade_game_state[G_FLAGS]=128;
    memory[0x8402]=1;arcade_life[L_PHASE]=LIFE_POST;
}
static void compare(void){
    assert(memory[0x861e]==arcade_life[L_TIMER]);
    uint8_t native=memory[0x98f0]!=0;
    assert(native==ArcadeGameOverTextVisible());
    if(native){
        assert(!memcmp(memory+0x98f0,cpu0+0x1305,8));
        assert(!memcmp(memory+0x9870,cpu0+0x12fd,8));
        for(unsigned n=0;n<4;n++)assert(memory[0x9970+n*2]==0);
    }
    checks++;
}
int main(int argc,char **argv){
    assert(argc==3);char path[1024];
    for(unsigned n=0;n<4;n++){
        snprintf(path,sizeof path,"%s/dd1a.%u",argv[1],n+1);FILE*f=fopen(path,"rb");assert(f);
        assert(fread(cpu0+n*4096,1,4096,f)==4096);fclose(f);
    }
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);
    const unsigned waits[]={0,1,8,130,600};
    for(unsigned scenario=0;scenario<5;scenario++){
        reset();run();assert(ArcadeLifeFrame(0));compare();
        assert(arcade_life[L_PHASE]==LIFE_GAME_OVER && arcade_life[L_TIMER]==65 && starts==1);
        assert(!ArcadeGameOverTextVisible());
        unsigned wait=waits[scenario],fields=0;
        while(arcade_life[L_PHASE]!=LIFE_FINISHED){
            unsigned busy=arcade_life[L_TIMER]==56 && wait;
            if(busy)wait--;
            memory[0x9a83]=busy;run();assert(ArcadeLifeFrame(busy));compare();
            assert(starts==1 && ++fields<1000);
        }
        assert(wait==0);
    }
    for(unsigned timer=1;timer<=65;timer++)for(unsigned busy=0;busy<2;busy++){
        reset();memory[0x8402]=17;memory[0x87cc]=6;
        memory[0x861e]=arcade_life[L_TIMER]=timer;arcade_life[L_PHASE]=LIFE_GAME_OVER;
        memory[0x9a83]=busy;
        if(timer!=65){memcpy(memory+0x98f0,cpu0+0x1305,8);memcpy(memory+0x9870,cpu0+0x12fd,8);}
        run();assert(ArcadeLifeFrame(busy));compare();assert(starts==0);
    }
    FILE*f=fopen(argv[2],"w");assert(f);
    fprintf(f,"{\"passed\":true,\"native_calls\":%u,\"state_checks\":%u,\"sound_wait_lengths\":[0,1,8,130,600],\"timer_sound_pairs\":130,\"word_codes\":[",calls,checks);
    for(unsigned n=0;n<8;n++)fprintf(f,"%s%u",n?",":"",cpu0[0x12fd+n]);
    fputs("],\"word_positions\":[",f);for(unsigned n=0;n<8;n++)fprintf(f,"%s%u",n?",":"",cpu0[0x1305+n]);
    fputs("]}\n",f);fclose(f);z80ex_destroy(cpu);
    printf("Native Game Over: PASS (%u CPU0 calls; entry delay, all 130 timer/sound pairs, five full wait trajectories, fixed word descriptors)\n",calls);
}
'''

def main():
    prefix=ARCADE/'default/test_tools/unpack/usr'
    out=ARCADE/'generated/gameover-rom.json'
    with tempfile.TemporaryDirectory(prefix='digdug-gameover-rom-') as temp:
        temp=Path(temp);source=temp/'test.c';exe=temp/'test';source.write_text(C)
        subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',
                        '-DDD_GAME_HOST','-DDD_GAME_COMBAT','-DDD_GAME_ROCKS','-DDD_GAME_LIFE',
                        '-DDD_GAME_PROGRESS','-DDD_GAME_FRUIT','-I'+str(ARCADE),'-I'+str(prefix/'include'),str(source),
                        *[str(ARCADE/name) for name in ('game_core.c','enemy_core.c','rock_core.c','combat_core.c','life_core.c','progress_core.c','fruit_core.c')],
                        '-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
        subprocess.run([str(exe),str(ROOT/'assets/arcade'),str(out)],check=True)
    result=json.loads(out.read_text())
    # Independent raw ROM glyph check: native 16x16 word sprites vs existing
    # 8x8 character shapes, at the coordinates read from the CPU0 tables.
    sprite=b''.join((ROOT/f'assets/arcade/dd1.{n}').read_bytes() for n in (15,14,13,12))
    chars=(ROOT/'assets/arcade/dd1.9').read_bytes()
    native=set();font=set()
    for slot in range(4):
        code=result['word_codes'][slot*2];x0=result['word_positions'][slot*2]-89
        assert result['word_codes'][slot*2+1]==12 and result['word_positions'][slot*2+1]==152
        for y in range(16):
            for x in range(16):
                at=((y&8)<<1)+(((x&8)^8)<<2)+(7-(x&7))+2*(y&4)
                byte=sprite[code*64+at]
                pen=int(bool(byte&(8>>(y&3))))+2*int(bool(byte&(128>>(y&3))))
                if pen:
                    assert pen==3;native.add((x0+x,y))
    for i,ch in enumerate('GAME OVER'):
        if ch==' ':continue
        code=0x1a+ord(ch)-ord('A')
        for y in range(8):
            for x in range(8):
                if chars[code*8+7-x]&(1<<y):font.add((i*8+x,y))
    assert native==font and len(native)==241
    result.update(word_opaque_pixels=241,word_pixels=sorted(map(list,native)),word_glyph_masks_match=True,
                  sprite_rom_sha256=hashlib.sha256(sprite).hexdigest(),character_rom_sha256=hashlib.sha256(chars).hexdigest(),
                  cpu0_sha256=hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1a.{n}').read_bytes() for n in range(1,5))).hexdigest(),
                  scope='Game Over timer, sound gate and word presence before console title policy; coin/continue and high-score cleanup excluded')
    out.write_text(json.dumps(result,indent=2)+'\n')
    print('Native Game Over glyphs: PASS (241 opaque pixels and ROM word positions match existing character shapes)')

if __name__=='__main__':main()
