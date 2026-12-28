#!/usr/bin/env python3
"""Fruit state/score and HUD comparisons using the supplied original Z80 ROMs."""
from pathlib import Path
import subprocess,tempfile,runpy
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
base=runpy.run_path(str(arcade/'tools/test_combat_core.py'))['c'].split('int main(')[0]
c=base+r'''
static uint32_t sounds;
void ArcadeLifeSound(uint8_t id){sounds|=1u<<id;}
static void init(unsigned round){
    memset(memory+0x8000,0,0x2000);ArcadeInitStage(round);ArcadeEnemiesInit();ArcadeRocksInit();ArcadeCombatInit();ArcadeLifeInit();ArcadeProgressInit();ArcadeFruitInit();
}
static void sync_fruit(void){
    memory[0x8400]=(arcade_progress[P_FLAGS]&P_ROUND_WAIT)?0xd8:0xf8;memory[0x8401]=arcade_game_state[G_FLAGS];memory[0x840d]=arcade_game_state[G_ROUND];
    memory[0x8799]=!!(arcade_fruit[F_STATE]&F_ROCK);
    memory[0x87da]=arcade_fruit[F_DROPS];word(0x87d4,arcade_fruit[F_CLOCK_LO]+256*arcade_fruit[F_CLOCK_HI]);
    memory[0x87f0]=arcade_game_state[G_ESCAPE];memory[0x87ef]=arcade_fruit[F_REMAIN];
    memory[0x989e]=(arcade_fruit[F_STATE]&F_VISIBLE)?113:0;memory[0x989f]=(arcade_fruit[F_STATE]&F_VISIBLE)?128:224;
    memory[0x98f7]=(arcade_fruit[F_STATE]&F_POPUP)?128:0;
    memory[0x98a2]=arcade_game_state[G_X];memory[0x98a3]=arcade_game_state[G_Y];
    memory[0x87a7]=!!(arcade_fruit[F_STATE]&F_AWARD);memory[0x9a93]=0;sounds=0;
    call(0x1b1e);
}
static void compare_fruit(unsigned scenario){
    unsigned timer=arcade_fruit[F_CLOCK_LO]+256*arcade_fruit[F_CLOCK_HI];
    if(memory[0x87da]!=arcade_fruit[F_DROPS] || memory[0x87d4]+256u*memory[0x87d5]!=timer || memory[0x87f0]!=arcade_game_state[G_ESCAPE] || memory[0x87ef]!=arcade_fruit[F_REMAIN]){
        fprintf(stderr,"fruit %u drops %u/%u clock %u/%u flags %u/%u remain %u/%u\n",scenario,memory[0x87da],arcade_fruit[F_DROPS],memory[0x87d4]+256*memory[0x87d5],timer,memory[0x87f0],arcade_game_state[G_ESCAPE],memory[0x87ef],arcade_fruit[F_REMAIN]);exit(1);
    }
    assert(!!memory[0x989e]==!!(arcade_fruit[F_STATE]&F_VISIBLE));
    assert(!!memory[0x98f7]==!!(arcade_fruit[F_STATE]&F_POPUP));
    assert(!!memory[0x87a7]==!!(arcade_fruit[F_STATE]&F_AWARD));
    assert(!!memory[0x9a93]==!!(sounds&(1u<<19)));
    assert(!!memory[0x8799]==!!(arcade_fruit[F_STATE]&F_ROCK));
}
static void fragment(unsigned start,unsigned end){
    z80ex_set_reg(cpu,regPC,start);z80ex_set_reg(cpu,regSP,0x8b7e);unsigned n=0;
    while(z80ex_get_reg(cpu,regPC)!=end){assert(n++<10000);z80ex_step(cpu);}calls++;
}
static void model_tick(void){
    arcade_game_state[G_DUG]=arcade_game_state[G_SOUND_EVENTS]=0;
    ArcadeFruitScore();ArcadeBonusFrame();ArcadeRoundTimers();
    ArcadeCombatPlayer(8,0);ArcadePlayerTerrain();ArcadeEscapeFrame();ArcadeFruitFrame();
    assert(!ArcadeRoundClear(0));ArcadeRocksFrame();ArcadeEnemiesFrame();ArcadeHarpoonFrame(48);ArcadePlayerContact();ArcadeDirtScore();
}
int main(int argc,char**argv){
    assert(argc==3);char file[16];for(unsigned n=0;n<4;n++){snprintf(file,sizeof file,"dd1a.%u",n+1);load(argv[1],file,cpu0rom+n*4096,4096);}
    load(argv[1],"dd1a.5",cpu1rom,4096);load(argv[1],"dd1a.6",cpu1rom+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);memcpy(memory,cpu1rom,8192);
    for(unsigned scenario=0;scenario<40000;scenario++){
        init(1+scenario%255);arcade_fruit[F_DROPS]=scenario%8;
        unsigned timer=(random32()>>8)%650;arcade_fruit[F_CLOCK_LO]=timer;arcade_fruit[F_CLOCK_HI]=timer>>8;
        arcade_fruit[F_REMAIN]=(random32()>>8)%71;
        arcade_fruit[F_STATE]=(scenario&1?F_ROCK:0)|(scenario&2?F_VISIBLE:0)|(scenario&4?F_POPUP:0);
        arcade_game_state[G_ESCAPE]=(scenario&8?32:0)|(scenario&16?64:0)|(scenario&3);
        arcade_game_state[G_FLAGS]=scenario%5==0?128:0;
        arcade_progress[P_FLAGS]=scenario%11==0?P_ROUND_WAIT:0;
        arcade_game_state[G_X]=scenario%3?113:112;arcade_game_state[G_Y]=scenario%7?128:127;
        sync_fruit();call(0x19e3);ArcadeFruitFrame();compare_fruit(scenario);
    }
    puts("  40000 original fruit drop/lifetime/contact/death/popup combinations match CPU1");
    for(unsigned round=1;round<256;round++){
        init(round);memcpy(memory,cpu1rom,8192);sync_fruit();
        unsigned expected=bcd(memory[0x87e7])*10;assert(ArcadeFruitValue()==expected);
        for(unsigned a=0;a<2;a++){
            unsigned units=a?99990:1990;ArcadeAddScore(units);sync_combat(48);memory[0x87a7]=1;
            memcpy(memory,cpu0rom,16384);fragment(0x02e8,0x0301);
            arcade_fruit[F_STATE]|=F_AWARD;ArcadeFruitScore();
            unsigned native=bcd(memory[0x8414])+100*bcd(memory[0x8415])+10000*bcd(memory[0x8416]);assert(native==ArcadeScore()*10);
            unsigned score=ArcadeScore();ArcadeFruitScore();assert(score==ArcadeScore());
        }
    }
    puts("  255 round selections and 510 deferred awards/score wraps match original ROM");
    memcpy(memory,cpu1rom,8192);
    for(unsigned scenario=0;scenario<8;scenario++){
        init(scenario?18:1);sync_fruit();
        for(unsigned tick=0;tick<710;tick++){
            if(tick==3 || tick==8 || tick==400){memory[0x8799]|=1;arcade_fruit[F_STATE]|=F_ROCK;}
            if(tick==20 && scenario&1){memory[0x8401]=128;arcade_game_state[G_FLAGS]=128;}
            if(tick==90 && scenario&1){memory[0x8401]=0;arcade_game_state[G_FLAGS]=0;}
            memory[0x98a2]=arcade_game_state[G_X]=(scenario&2 || tick<100)?80:113;
            memory[0x98a3]=arcade_game_state[G_Y]=128;memory[0x9a93]=0;sounds=0;
            call(0x19e3);ArcadeFruitFrame();compare_fruit(40000+scenario*710+tick);
        }
    }
    puts("  8 complete fruit appearance, delayed pickup, timeout and death trajectories match CPU1");
    for(unsigned scenario=0;scenario<12;scenario++){
        init(1);arcade_fruit[F_DROPS]=scenario&1;memcpy(memory,cpu1rom,8192);sync_fruit();
        memcpy(memory,cpu0rom,16384);
        for(unsigned n=1;n<=1+scenario%2;n++){
            ArcadeRockSet(n,160,0x88,0,0,0x32);
            unsigned at=0x8465+n*8;memory[at]=ArcadeRockX(n);memory[at+1]=160;memory[at+2]=0x88;memory[at+3]=memory[at+4]=0;
            z80ex_set_reg(cpu,regHL,at);call(0x1f75);ArcadeRockStep(n);
        }
        assert((memory[0x8799]&1)==!!(arcade_fruit[F_STATE]&F_ROCK));
        memcpy(memory,cpu1rom,8192);call(0x19e3);ArcadeFruitFrame();compare_fruit(50000+scenario);
    }
    puts("  12 actual rock-removal signals, including two removals sharing one native latch, match CPU0/CPU1");
    memcpy(memory,cpu0rom,16384);
    init(1);ArcadeAddScore(49999);ArcadeAddScore(50000);
    for(unsigned scenario=0;scenario<10000;scenario++){
        init(1+scenario%255);unsigned units=(random32()>>8)%100000;
        ArcadeAddScore(units/2);ArcadeAddScore(units-units/2);sync_combat(48);memory[0x87cc]=0;
        memory[0x8927]=0x90;memory[0x8928]=memory[0x8929]=0x99;
        call(0x14e9);call(0x1432);call(0x144f);call(0x14de);
        /* Compare original score glyphs at their new compact positions. */
        for(unsigned n=0;n<6;n++){
            unsigned player=vram[4+n],high=vram[14+n];
            assert(memory[0x83fcu-n]==(player==251?140:player-208+0x10));
            assert(memory[0x83f2u-n]==(high==251?140:high-208+0x10));
        }
        assert(vram[1]==209 && vram[2]==239);
        assert(vram[11]==231 && vram[12]==232);
    }
    puts("  10000 compact HUD score/high-score values and leading-zero rules match CPU0; 1P/HI labels verified");
    init(1);arcade_game_state[G_FLAGS]=16;memory[0x8401]=16;memory[0x8400]=0xf8;memory[0x896c]=memory[0x8785]=memory[0x9a81]=0;
    fragment(0x05c7,0x0a27);ArcadeIntroStart();ArcadeLifeFrame(0);
    assert(memory[0x8401]==arcade_game_state[G_FLAGS]);assert(memory[0x85d5]==arcade_life[L_TIMER]);assert(memory[0x9a81]==!!(sounds&(1u<<1)));
    for(unsigned tick=0;tick<300;tick++){
        memory[0x9a81]=1;fragment(0x05c7,0x0a27);ArcadeLifeFrame(0);assert(memory[0x85d5]==arcade_life[L_TIMER]);
    }
    memory[0x9a81]=0;arcade_intro=0;
    for(unsigned tick=0;tick<120;tick++){fragment(0x05c7,0x0a27);ArcadeLifeFrame(0);assert(memory[0x85d5]==arcade_life[L_TIMER]);}
    assert(arcade_life[L_TIMER]==0);ArcadeLifeFrame(0);assert(arcade_life[L_PHASE]==LIFE_ACTIVE);
    puts("  Original opening-tune gate and following 120-tick READY countdown match CPU0");
    for(unsigned popup=0;popup<2;popup++){
        init(1);for(unsigned n=0;n<8;n++)arcade_enemies[n*E_SIZE+E_CONTROL]=128;
        sync_combat(48);memory[0x9822]=2;memory[0x98f5]=0;memory[0x98f7]=popup?128:0;
        arcade_fruit[F_STATE]=popup?F_POPUP:0;arcade_popup[1]=popup?128:0;arcade_rock_popup[1]=0;
        z80ex_set_reg(cpu,regPC,0x0949);z80ex_set_reg(cpu,regSP,0x8b7e);unsigned steps=0;
        while(z80ex_get_reg(cpu,regPC)!=0x09e6 && z80ex_get_reg(cpu,regPC)!=0x0a27){assert(steps++<10000);z80ex_step(cpu);}calls++;
        assert(ArcadeRoundClear(0)==(z80ex_get_reg(cpu,regPC)==0x0a27));
    }
    puts("  Fruit-popup round-clear gates match CPU0");
    FILE*f=fopen(argv[2],"w");assert(f);fputs("[",f);
    for(unsigned which=0;which<4;which++){
        init(which==1 || which==3?18:1);arcade_intro=0;arcade_game_state[G_X]=which==2?81:113;arcade_game_state[G_Y]=128;
        ArcadeAddScore(which==3?49995:995);ArcadeAddScore(which==3?49995:995);
        memset(arcade_game_state+G_ENEMY_SPEED,0,7);
        for(unsigned n=0;n<8;n++){uint8_t*e=arcade_enemies+n*E_SIZE;e[E_STATE]=n>=4;e[E_CONTROL]=0;e[E_X]=209;e[E_Y]=224;e[E_CLOCK]=0;e[E_TIMER]=100;e[E_SPRITE]=n>=4?0x24:0x20;}
        for(unsigned n=1;n<7;n++)ArcadeRockSet(n,96,255,0,0,0x1e);
        arcade_fruit[F_DROPS]=1;arcade_fruit[F_STATE]=F_ROCK;
        if(which==3){arcade_fruit[F_DROPS]=3;arcade_fruit[F_STATE]=F_VISIBLE;arcade_fruit[F_REMAIN]=70;arcade_fruit[F_CLOCK_LO]=85;arcade_fruit[F_CLOCK_HI]=2;arcade_game_state[G_ESCAPE]=32;}
        fprintf(f,"%s{\"case\":%u,\"round\":%u,\"state\":",which?",":"",which,arcade_game_state[G_ROUND]);json_bytes(f,arcade_game_state,54);
        fputs(",\"enemies\":",f);json_bytes(f,arcade_enemies,88);fputs(",\"rocks\":",f);json_bytes(f,arcade_rocks,18);
        fputs(",\"life\":",f);json_bytes(f,arcade_life,4);fputs(",\"progress\":",f);json_bytes(f,arcade_progress,4);
        fputs(",\"fruit\":",f);json_bytes(f,arcade_fruit,5);fputs(",\"vram\":",f);json_bytes(f,vram,1008);fputs(",\"fields\":[",f);
        unsigned fields=which==2?610:160;
        for(unsigned field=0;field<fields;field++){
            unsigned ticks=ArcadeGameTicks();while(ticks--)model_tick();
            fprintf(f,"%s{\"state\":",field?",":"");json_bytes(f,arcade_game_state,54);fputs(",\"fruit\":",f);json_bytes(f,arcade_fruit,5);fputs("}",f);
        }
        fputs("]}",f);
    }
    fputs("]\n",f);fclose(f);z80ex_destroy(cpu);
    printf("Arcade fruit: PASS (%u original Z80 executions; 1090 AVR field vectors)\n",calls);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'fruit_oracle.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-DDD_GAME_HOST','-DDD_GAME_COMBAT','-DDD_GAME_ROCKS','-DDD_GAME_LIFE','-DDD_GAME_PROGRESS','-DDD_GAME_FRUIT','-DDD_GAME_HUD','-I'+str(arcade),'-I'+str(prefix/'include'),str(path),*[str(arcade/name) for name in ('game_core.c','enemy_core.c','rock_core.c','combat_core.c','life_core.c','progress_core.c','fruit_core.c')],'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/fruit-vectors.json')],check=True)
