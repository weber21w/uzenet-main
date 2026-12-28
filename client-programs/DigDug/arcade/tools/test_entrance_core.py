#!/usr/bin/env python3
"""Compare the compact entrance decoder with independent original Z80 calls."""
from pathlib import Path
import runpy,subprocess,tempfile
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
base=runpy.run_path(str(arcade/'tools/test_game_core.py'))['c'].split('int main(')[0]
slots=[0x22,0x64,0x6c,2,4,6,0x24,0x26,0x28,0x54,0x56,0x58,0x5a,0]
addresses=[a for slot in slots for a in (0x9800+slot,0x9801+slot,0x9880+slot,0x9881+slot,0x9900+slot)]+[0x98c1]
c=base+'static const unsigned entrance_addresses[]={'+','.join(map(str,addresses))+'};\n'+r'''
#define PROGMEM
#include "generated/game_assets.inc"
uint8_t arcade_intro,arcade_enemies[88];
static void bytes(FILE*f,const uint8_t*p,unsigned count){for(unsigned n=0;n<count;n++)fprintf(f,"%s%u",n?",":"",p[n]);}
static void compare(void){
    assert(arcade_game_state[4]==(memory[0x8658]&15));
    for(unsigned n=0;n<71;n++)assert(arcade_enemies[n]==memory[entrance_addresses[n]]);
    unsigned row=(memory[0x98c1]+20u)>>3;
    for(unsigned n=0;n<1008;n++){
        unsigned y=n/28,x=n%28,want=arcade_entrance_mapping[memory[visible[n]]];
        if(y>=4 && y<14 && x>=4 && x<24)want=0;
        for(unsigned d=0;d<sizeof arcade_entrance_decor;d+=3)
            if(n==(unsigned)(arcade_entrance_decor[d]+256u*arcade_entrance_decor[d+1]))want=arcade_entrance_decor[d+2];
        if(y>=row && y<row+8 && x>=4 && x<24)want=arcade_entrance_logo[(y-row)*20+x-4];
        if(vram[n]!=128+want){fprintf(stderr,"Entrance tile %u C=%u native presentation=%u\n",n,vram[n],128+want);exit(1);}
    }
}
static void init(void){
    memset(memory+0x8000,0,0x2000);memset(memory+0x8000,127,1024);
    memory[0x8657]=0x43;call(0x049b);
    ArcadeInitStage(1);arcade_intro=130;ArcadeEntranceInit();
}
int main(int argc,char**argv){
    assert(argc==3);load(argv[1],"dd1a.5",memory,4096);load(argv[1],"dd1a.6",memory+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);
    for(unsigned pass=0;pass<8;pass++){
        init();compare();unsigned tick=0;
        do{call(0x049b);unsigned active=ArcadeEntranceStep();compare();assert(active==((memory[0x8658]&15)!=2));tick++;}while((memory[0x8658]&15)!=2);
        assert(tick==1180);assert(!ArcadeEntranceStep());
    }
    puts("  Eight full native entrances: 71 tracked sprite bytes, phase and adapted background match on every tick");
    init();FILE*f=fopen(argv[2],"w");assert(f);
    fputs("{\"state\":[",f);bytes(f,arcade_game_state,54);fputs("],\"sprites\":[",f);bytes(f,arcade_enemies,71);fputs("],\"vram\":[",f);bytes(f,vram,1008);fputs("],\"fields\":[",f);
    unsigned field=0;
    do{
        unsigned ticks=ArcadeGameTicks();while(ticks--){if((memory[0x8658]&15)!=2)call(0x049b);ArcadeEntranceStep();compare();}
        fprintf(f,"%s{\"state\":[",field?",":"");bytes(f,arcade_game_state,54);fputs("],\"sprites\":[",f);bytes(f,arcade_enemies,71);fputs("],\"vram\":[",f);bytes(f,vram,1008);fputs("]}",f);field++;
    }while((memory[0x8658]&15)!=2);
    fputs("]}\n",f);fclose(f);z80ex_destroy(cpu);
    printf("Arcade entrance: PASS (%u actual Z80 executions; %u linked field vectors)\n",calls,field);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'entrance.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-DDD_GAME_HOST','-I'+str(arcade),'-I'+str(prefix/'include'),str(path),str(arcade/'game_core.c'),str(arcade/'entrance_core.c'),'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/entrance-vectors.json')],check=True)
