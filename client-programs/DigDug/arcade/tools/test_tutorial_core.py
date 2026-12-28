#!/usr/bin/env python3
"""Independently execute CPU1 and compare every tutorial state/tile update."""
from pathlib import Path
import runpy,subprocess,tempfile
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
base=runpy.run_path(str(arcade/'tools/test_game_core.py'))['c'].split('int main(')[0]
slots=[0x22,0x64,0x6c,2,4,6,0x24,0x26,0x28,0x74,0x76,0x78,0x7a,0x7c]
addresses=[a for slot in slots for a in (0x9800+slot,0x9801+slot,0x9880+slot,0x9881+slot,0x9900+slot)]
c=base+'static const unsigned tutorial_addresses[]={'+','.join(map(str,addresses))+'};\n'+r'''
#define PROGMEM
#include "generated/game_assets.inc"
uint8_t arcade_intro,arcade_enemies[88];
static void bytes(FILE*f,const uint8_t*p,unsigned count){for(unsigned n=0;n<count;n++)fprintf(f,"%s%u",n?",":"",p[n]);}
static void compare(void){
    assert(arcade_game_state[4]==(memory[0x8658]&15));
    for(unsigned n=0;n<70;n++)assert(arcade_enemies[n]==memory[tutorial_addresses[n]]);
    for(unsigned n=0;n<1008;n++){
        if(vram[n]!=128+arcade_tutorial_mapping[memory[visible[n]]]){
            fprintf(stderr,"Tutorial tile %u native=%u atlas=%u C=%u\n",n,memory[visible[n]],arcade_tutorial_mapping[memory[visible[n]]],vram[n]);exit(1);
        }
    }
}
static void init(void){
    memset(memory+0x8000,0,0x2000);memset(memory+0x8000,127,1024);
    memory[0x8657]=0x43;memory[0x8658]=1;call(0x049b);memory[0x8658]=2;call(0x049b);
    ArcadeInitStage(1);arcade_intro=130;ArcadeTutorialInit();
}
int main(int argc,char**argv){
    assert(argc==3);load(argv[1],"dd1a.5",memory,4096);load(argv[1],"dd1a.6",memory+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);
    for(unsigned pass=0;pass<8;pass++){
        init();compare();unsigned tick=0;
        do{call(0x049b);unsigned active=ArcadeTutorialStep();compare();assert(active==((memory[0x8658]&15)!=6));tick++;}while((memory[0x8658]&15)!=6);
        assert(tick==1050);assert(!ArcadeTutorialStep());
    }
    puts("  Eight full native tutorials: all 70 sprite bytes, phase changes and 1008 background cells match CPU1 on every tick");
    init();FILE*f=fopen(argv[2],"w");assert(f);
    fputs("{\"state\":[",f);bytes(f,arcade_game_state,54);fputs("],\"sprites\":[",f);bytes(f,arcade_enemies,70);fputs("],\"vram\":[",f);bytes(f,vram,1008);fputs("],\"fields\":[",f);
    unsigned field=0;
    do{
        unsigned ticks=ArcadeGameTicks();while(ticks--){if((memory[0x8658]&15)!=6)call(0x049b);ArcadeTutorialStep();compare();}
        fprintf(f,"%s{\"state\":[",field?",":"");bytes(f,arcade_game_state,54);fputs("],\"sprites\":[",f);bytes(f,arcade_enemies,70);fputs("],\"vram\":[",f);bytes(f,vram,1008);fputs("]}",f);field++;
    }while((memory[0x8658]&15)!=6);
    fputs("]}\n",f);fclose(f);z80ex_destroy(cpu);
    printf("Arcade tutorial: PASS (%u actual Z80 executions; %u linked field vectors)\n",calls,field);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'tutorial.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-DDD_GAME_HOST','-I'+str(arcade),'-I'+str(prefix/'include'),str(path),str(arcade/'game_core.c'),str(arcade/'tutorial_core.c'),'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/tutorial-vectors.json')],check=True)
