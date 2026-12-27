#!/usr/bin/env python3
"""Execute actual CPU0/CPU1 routines as the terrain/player port's oracle."""
from pathlib import Path
import subprocess,tempfile,re
root=Path(__file__).resolve().parents[2];arcade=root/'arcade';prefix=arcade/'default/test_tools/unpack/usr'
source=(arcade/'reference/digdug-decomp/src/video.rs').read_text();table=source.split('pub const TILEADDR',1)[1].split('= [',1)[1].split('];',1)[0]
addresses=[int(v) for v in re.findall(r'\d+',table)];assert len(addresses)==1008
c=r'''
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <z80ex/z80ex.h>
#include "game_core.h"
uint8_t vram[1009],arcade_game_state[54];
static uint8_t memory[65536],cpu0rom[16384],cpu1rom[8192];
static uint8_t rd(Z80EX_CONTEXT*c,uint16_t a,int m,void*u){(void)c;(void)m;(void)u;return memory[a];}
static void wr(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)u;memory[a]=v;}
static uint8_t pr(Z80EX_CONTEXT*c,uint16_t a,void*u){(void)c;(void)a;(void)u;return 255;}
static void pw(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)a;(void)v;(void)u;}
static uint8_t ir(Z80EX_CONTEXT*c,void*u){(void)c;(void)u;return 255;}
static Z80EX_CONTEXT*cpu;
static unsigned calls,rng=1;
static unsigned random32(void){rng=rng*1664525u+1013904223u;return rng;}
static void call(unsigned address){
    memory[0x8b7e]=memory[0x8b7f]=255;z80ex_set_reg(cpu,regSP,0x8b7e);z80ex_set_reg(cpu,regPC,address);
    unsigned instructions=0;while(z80ex_get_reg(cpu,regPC)!=65535){assert(instructions++<100000);z80ex_step(cpu);}calls++;
}
static void word(unsigned address,unsigned value){memory[address]=value;memory[address+1]=value>>8;}
static void load(const char*base,const char*name,uint8_t*dest,unsigned length){
    char path[1024];snprintf(path,sizeof path,"%s/%s",base,name);FILE*f=fopen(path,"rb");assert(f);assert(fread(dest,1,length,f)==length);fclose(f);
}
static unsigned quad[4]={0x8230,0x8210,0x8231,0x8211};
static const uint8_t codes[]={0,1,2,3,4,5,6,7,8,9,10,11,12,126,127,140,141,142,143,144};
static void compare_quad(unsigned scenario){
    for(unsigned n=0;n<4;n++)if(memory[quad[n]]!=ArcadeReadTile(quad[n])){
        fprintf(stderr,"carve scenario %u address %04x native %02x C %02x\n",scenario,quad[n],memory[quad[n]],ArcadeReadTile(quad[n]));exit(1);
    }
    assert((memory[0x8656]&4)==(arcade_game_state[G_DUG]&4));
}
'''
c+='static const unsigned visible[]={'+','.join(str(0x8000+a) for a in addresses)+'};\n'
c+=r'''
int main(int argc,char**argv){
    assert(argc==3);char file[16];for(unsigned n=0;n<4;n++){snprintf(file,sizeof file,"dd1a.%u",n+1);load(argv[1],file,cpu0rom+n*4096,4096);}
    load(argv[1],"dd1a.5",cpu1rom,4096);load(argv[1],"dd1a.6",cpu1rom+4096,4096);
    /* The reference TILEADDR table is independent of the compact mapper. */
    uint16_t expected_cells[65536];
    for(unsigned a=0;a<65536;a++)expected_cells[a]=0xffffu;
    for(unsigned n=0;n<1008;n++)expected_cells[visible[n]]=n;
    for(unsigned a=0;a<65536;a++)assert(ArcadeScreenCell(a)==expected_cells[a]);
    puts("  all 65536 native addresses match the independent screen table");
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);
    for(unsigned round=1;round<256;round++){
        memset(memory,0,sizeof memory);memcpy(memory,cpu0rom,16384);memset(memory+0x8000,12,1024);z80ex_reset(cpu);
        memory[0x8627]=round;memory[0x8785]=1;call(0x17ae);call(0x18ac);ArcadeInitStage(round);
        for(unsigned n=0;n<1008;n++){
            assert(ArcadeScreenCell(visible[n])==n);
            if(memory[visible[n]]!=ArcadeReadTile(visible[n])){
                fprintf(stderr,"round %u cell %u address %04x native %02x C %02x\n",round,n,visible[n],memory[visible[n]],ArcadeReadTile(visible[n]));return 1;
            }
        }
        call(0x1a39);call(0x1a94);call(0x1ac6);
        for(unsigned n=0;n<8;n++){
            unsigned raw=ArcadeSpawn(0,n);assert(memory[0x8529+n*16]==(raw?((raw<<4)+1)&255:0));
            assert(memory[0x852a+n*16]==(raw?raw&240:0));
            raw=ArcadeSpawn(1,n);assert(memory[0x8465+n*8]==(raw?((raw<<4)+1)&255:0));
            assert(memory[0x8466+n*8]==(raw?raw&240:96));
        }
    }
    printf("  255 round layouts, center shafts, all 4080 monster/rock slots match CPU0\n");
    memcpy(memory,cpu1rom,8192);ArcadeInitStage(1);z80ex_reset(cpu);
    for(unsigned x=0;x<256;x++)for(unsigned y=0;y<256;y++)for(unsigned dir=0;dir<8;dir+=2){
        memory[0x98a2]=arcade_game_state[G_X]=x;memory[0x98a3]=arcade_game_state[G_Y]=y;
        memory[0x85ae]=arcade_game_state[G_DIR]=dir;
        call(0x1136);ArcadePlayerMoveTwo();
        assert(memory[0x98a2]==arcade_game_state[G_X]&&memory[0x98a3]==arcade_game_state[G_Y]);
        memory[0x98a2]=x;memory[0x98a3]=y;memory[0x85ae]=dir;memory[0x85af]=(dir+2)&7;memory[0x8657]=0;
        call(0x118f);assert(((z80ex_get_reg(cpu,regAF)>>8)&1)==ArcadeTurnAllowed(dir,x,y));
    }
    printf("  262144 two-pixel moves and 262144 grid-turn decisions match CPU1\n");
    unsigned scenario=0;
    for(unsigned dir=0;dir<8;dir+=2)for(unsigned a=0;a<20;a++)for(unsigned b=0;b<20;b++){
        for(unsigned n=0;n<4;n++){word(0x85d6+n*2,quad[n]);memory[quad[n]]=127;ArcadeWriteTile(quad[n],127);}
        unsigned first=dir==0?2:dir==6?1:0,second=dir==0?3:dir==4?1:dir==2?2:3;
        memory[quad[first]]=codes[a];memory[quad[second]]=codes[b];ArcadeWriteTile(quad[first],codes[a]);ArcadeWriteTile(quad[second],codes[b]);
        memory[0x85ae]=dir;memory[0x8656]=arcade_game_state[G_DUG]=0;
        call(0x140a);uint16_t q[4]={quad[0],quad[1],quad[2],quad[3]};ArcadeCarveFront(q,dir);compare_quad(scenario++);
    }
    for(unsigned dir=0;dir<8;dir+=2)for(unsigned prev=0;prev<8;prev+=2)for(unsigned reverse=0;reverse<2;reverse++)for(unsigned a=0;a<20;a++)for(unsigned b=0;b<20;b++){
        unsigned first=dir==0?2:dir==6?1:0,second=dir==0?3:dir==4?1:dir==2?2:3;
        for(unsigned n=0;n<4;n++){memory[quad[n]]=127;ArcadeWriteTile(quad[n],127);}
        memory[quad[first]]=codes[a];memory[quad[second]]=codes[b];ArcadeWriteTile(quad[first],codes[a]);ArcadeWriteTile(quad[second],codes[b]);
        memory[0x98a2]=arcade_game_state[G_X]=0x71;memory[0x98a3]=arcade_game_state[G_Y]=0x80;
        memory[0x85ae]=dir;memory[0x85af]=prev;memory[0x8401]=reverse?128:0;memory[0x8656]=arcade_game_state[G_DUG]=0;
        call(0x14ef);uint16_t q[4]={quad[0],quad[1],quad[2],quad[3]};ArcadeCarveBack(q,dir,prev,reverse);compare_quad(scenario++);
    }
    printf("  %u front/back tunnel transforms, including reversals, sky, intersections and dirt score flag match CPU1\n",scenario);
    /* CPU1 $104E chooses native0/2 when digging and4/6 on open tiles.
     * This is the display state, independent of the dirt-scoring latch. */
    memcpy(memory,cpu1rom,8192);
    for(unsigned direction=0;direction<8;direction+=2)for(unsigned flags=0;flags<256;flags+=16){
        memory[0x85ae]=direction;memory[0x8401]=flags;call(0x104e);
        assert(memory[0x9822]==(direction==0||direction==4?0:2)+((flags&16)?4:0));
        assert(memory[0x9922]==(direction==4?1:direction==6?2:0));
    }
    puts("  64 native player sprite selections: distinct dirt/open-tunnel pairs and direction flips");
    for(unsigned scenario=0;scenario<100000;scenario++){
        uint8_t round=(random32()>>24)|1;arcade_game_state[G_ROUND]=round;
        for(unsigned n=0;n<8;n++){unsigned raw=ArcadeSpawn(1,n);memory[0x8465+n*8]=raw?((raw<<4)+1)&255:0;memory[0x8466+n*8]=raw?raw&240:96;}
        memory[0x98a2]=arcade_game_state[G_X]=17+(random32()>>24)%209;
        memory[0x98a3]=arcade_game_state[G_Y]=8+(random32()>>24)%233;
        memory[0x85ae]=arcade_game_state[G_DIR]=((random32()>>24)%4)*2;
        memory[0x85af]=arcade_game_state[G_PREVIOUS]=((random32()>>24)%4)*2;
        memory[0x85b3]=arcade_game_state[G_CLOCK]=random32()>>24;
        memory[0x85b2]=arcade_game_state[G_ANIM]=random32()>>24;
        memory[0x8401]=arcade_game_state[G_FLAGS]=(random32()>>24)&16;
        memory[0x8785]=memory[0x8657]=0;
        unsigned requested=((random32()>>24)%5)*2;memory[0x85b0]=requested;
        call(0x10c7);ArcadePlayerFrame(requested);
        const unsigned native[]={0x98a2,0x98a3,0x85ae,0x85af,0x85b3,0x8401,0x85b2};
        for(unsigned n=0;n<7;n++)if(memory[native[n]]!=arcade_game_state[n]){
            fprintf(stderr,"player scenario %u field %u address %04x native %02x C %02x\n",scenario,n,native[n],memory[native[n]],arcade_game_state[n]);return 1;
        }
    }
    printf("  100000 full movement calls: input/facing, idle, carry clock, rock blocking, animation and bounds match CPU1\n");
    for(unsigned test=0;test<20000;test++){
        for(unsigned n=0;n<1008;n++){
            uint8_t code=codes[(random32()>>24)%20];memory[visible[n]]=code;ArcadeWriteTile(visible[n],code);
        }
        memory[0x98a2]=arcade_game_state[G_X]=17+(random32()>>24)%209;
        memory[0x98a3]=arcade_game_state[G_Y]=8+(random32()>>24)%233;
        memory[0x85ae]=arcade_game_state[G_DIR]=((random32()>>24)%4)*2;
        memory[0x85af]=arcade_game_state[G_PREVIOUS]=((random32()>>24)%4)*2;
        memory[0x8401]=arcade_game_state[G_FLAGS]=(random32()>>24)&145;
        memory[0x8656]=arcade_game_state[G_DUG]=random32()>>24;
        uint16_t before=random32()>>12;
        word(0x85d6,before);arcade_game_state[G_QUAD_LO]=before;arcade_game_state[G_QUAD_HI]=before>>8;
        memory[0x8646]=arcade_game_state[G_STATUS]=(random32()>>24)&1;
        call(0x130e);ArcadePlayerTerrain();
        assert(memory[0x8401]==arcade_game_state[G_FLAGS]);assert(memory[0x8656]==arcade_game_state[G_DUG]);
        assert(memory[0x85d6]==arcade_game_state[G_QUAD_LO]&&memory[0x85d7]==arcade_game_state[G_QUAD_HI]);
        for(unsigned n=0;n<1008;n++)if(memory[visible[n]]!=ArcadeReadTile(visible[n])){
            fprintf(stderr,"terrain test %u cell %u address %04x native %02x C %02x x=%u y=%u dir=%u prev=%u flags=%02x q=%04x\n",test,n,visible[n],memory[visible[n]],ArcadeReadTile(visible[n]),arcade_game_state[G_X],arcade_game_state[G_Y],arcade_game_state[G_DIR],arcade_game_state[G_PREVIOUS],arcade_game_state[G_FLAGS],memory[0x85d6]+memory[0x85d7]*256);return 1;
        }
    }
    printf("  20000 combined terrain updates on randomized fields match CPU1, including score/turn/death guards\n");
    memset(arcade_game_state+G_TIME_0,0,4);uint64_t native_ticks=0;
    for(unsigned video=1;video<=100000;video++){
        native_ticks+=ArcadeGameTicks();assert(native_ticks==(uint64_t)video*23842000/23624997);
    }
    printf("  100000 video fields preserve the exact arcade/Uzebox logical-clock ratio\n");
    FILE* vectors=fopen(argv[2],"w");assert(vectors);fputs("[",vectors);
    for(unsigned which=0;which<5;which++){
        memset(memory,0,sizeof memory);memcpy(memory,cpu0rom,16384);memset(memory+0x8000,12,1024);z80ex_reset(cpu);
        memory[0x8627]=1;memory[0x8785]=1;call(0x17ae);call(0x18ac);call(0x1ac6);memcpy(memory,cpu1rom,8192);
        memory[0x98a2]=0x71;memory[0x98a3]=0x80;memory[0x85ae]=memory[0x85af]=2;memory[0x8401]=16;
        memory[0x8785]=0;for(unsigned n=0;n<4;n++)word(0x85d6+n*2,quad[n]);
        fprintf(vectors,"%s{\"case\":%u,\"fields\":[",which?",":"",which);
        for(unsigned field=0;field<64;field++){
            const unsigned turns[]={0,2,4,6};unsigned request=which<4?turns[which]:(field<16?0:field<24?8:field<40?2:field<56?4:6);
            memory[0x85b0]=request;memory[0x8656]=0;call(0x10c7);call(0x130e);
            const unsigned state[]={0x98a2,0x98a3,0x85ae,0x85af,0x85b3,0x8401,0x85b2,0x8627,0x8656};
            fprintf(vectors,"%s{\"input\":%u,\"state\":[",field?",":"",request);
            for(unsigned n=0;n<9;n++)fprintf(vectors,"%s%u",n?",":"",memory[state[n]]);
            fputs("]}",vectors);
        }
        fputs("]}",vectors);
    }
    fputs("]\n",vectors);fclose(vectors);
    z80ex_destroy(cpu);printf("Arcade game core: PASS (%u original Z80 subroutine calls; 320 original-ROM field vectors saved)\n",calls);
}
'''
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'game_oracle.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined','-DDD_GAME_HOST','-I'+str(arcade),
                    '-I'+str(prefix/'include'),str(path),str(arcade/'game_core.c'),'-L'+str(prefix/'lib/x86_64-linux-gnu'),
                    '-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/player-vectors.json')],check=True)
