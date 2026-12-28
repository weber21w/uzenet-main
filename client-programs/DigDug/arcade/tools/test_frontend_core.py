#!/usr/bin/env python3
"""Demo script interpreter differential tests against actual CPU1 instructions."""
from pathlib import Path
import subprocess,tempfile,runpy
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
base=runpy.run_path(str(arcade/'tools/test_game_core.py'))['c'].split('int main(')[0]
c=base+r'''
uint8_t arcade_intro,arcade_progress[4];
uint32_t ArcadeHighScore(void){return 1000;}
static unsigned fragment(void){
    z80ex_set_reg(cpu,regPC,0x0180);z80ex_set_reg(cpu,regSP,0x8b7e);unsigned steps=0;
    while(z80ex_get_reg(cpu,regPC)!=0x01c0 && z80ex_get_reg(cpu,regPC)!=0x02df){assert(steps++<1000);z80ex_step(cpu);}calls++;
    return z80ex_get_reg(cpu,regPC)==0x01c0;
}
static void sync_demo(void){
    unsigned base=(arcade_intro&2)?0x166d:0x15e3,index=arcade_demo[0];
    word(0x865a,base+index*3);memory[0x865c]=126-index;word(0x865e,arcade_demo[1]+256*arcade_demo[2]);
    memory[0x8677]=index?memory[base+(index-1)*3]:56;memory[0x8970]=0x55;
}
static unsigned compare(void){
    unsigned active=fragment(),actual=ArcadeDemoStep();assert(actual==active);
    assert(memory[0x865e]+256*memory[0x865f]==arcade_demo[1]+256*arcade_demo[2]);
    assert(memory[0x865c]==126-arcade_demo[0]);
    if(active){assert(memory[0x8970]==ArcadeDemoCommand());unsigned base=(arcade_intro&2)?0x166d:0x15e3;assert(memory[0x865a]+256u*memory[0x865b]==base+arcade_demo[0]*3);}
    return active;
}
int main(int argc,char**argv){
    assert(argc==3);load(argv[1],"dd1a.5",cpu1rom,4096);load(argv[1],"dd1a.6",cpu1rom+4096,4096);memcpy(memory,cpu1rom,8192);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);
    for(unsigned n=0;n<100000;n++){
        ArcadeDemoInit(n&2);arcade_demo[0]=(random32()>>8)%127;
        unsigned timer=n%3?(random32()>>8)%1024:0;arcade_demo[1]=timer;arcade_demo[2]=timer>>8;
        if(!arcade_demo[0] && timer)arcade_demo[0]=1;
        sync_demo();compare();
    }
    puts("  100000 demo command/count/duration/terminal states match CPU1 $0180..$01BD");
    FILE*f=fopen(argv[2],"w");assert(f);fputs("[",f);
    for(unsigned which=0;which<2;which++){
        ArcadeDemoInit(which*2);sync_demo();fprintf(f,"%s{\"alternate\":%u,\"fields\":[",which?",":"",which*2);
        unsigned tick=0;while(!ArcadeDemoFinished() && compare()){
            fprintf(f,"%s[%u,%u,%u,%u]",tick?",":"",arcade_demo[0],arcade_demo[1],arcade_demo[2],ArcadeDemoCommand());tick++;assert(tick<20000);
        }
        fprintf(f,"]}");printf("  Original demo %u: %u native input ticks through its data boundary\n",which,tick);
    }
    fputs("]\n",f);fclose(f);
    char file[16];for(unsigned n=0;n<4;n++){snprintf(file,sizeof file,"dd1a.%u",n+1);load(argv[1],file,memory+n*4096,4096);}
    for(unsigned n=0;n<4;n++){
        memory[0x8657]=2;memory[0x8400]=0;memory[0x840d]=n*85;memory[0x8787]=255;
        call(0x17f8);assert(memory[0x840d]==2);call(0x19a3);call(0x19f7);
        assert(memory[0x840d]==3 && memory[0x8627]==3);
    }
    puts("  CPU0 demo initialization forces round 3, independent of the previous game round");
    memcpy(memory,cpu1rom,8192);memory[0x8657]=2;memory[0x8410]=3;memory[0x840d]=3;memory[0x8400]=0;call(0x1b9f);
    assert(memory[0x87bd]==cpu1rom[0x1bfeu+32+2]);
    puts("  CPU1 attract mode selects difficulty bank 2");
    arcade_intro=0;ArcadeTitleInit();assert(arcade_intro==130 && arcade_demo[1]==255);
    for(unsigned n=0;n<254;n++){assert(ArcadeTitleTick());}
    assert(!ArcadeTitleTick());
    ArcadeDemoInit(2);ArcadeTitleInit();assert(arcade_intro==128);ArcadeDemoInit(0);ArcadeTitleInit();assert(arcade_intro==130);
    for(unsigned n=0;n<1008;n++)assert(vram[n]>=128);
    printf("Arcade frontend: PASS (%u actual Z80 fragments; title hold and alternating-demo console policy)\n",calls);z80ex_destroy(cpu);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'front.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-DDD_GAME_HOST','-I'+str(arcade),'-I'+str(prefix/'include'),str(path),str(arcade/'game_core.c'),str(arcade/'frontend_core.c'),'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/frontend-vectors.json')],check=True)
