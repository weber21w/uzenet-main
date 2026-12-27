#!/usr/bin/env python3
"""Original-ROM comparisons for scoring, escape, timers and round progression."""
from pathlib import Path
import subprocess,tempfile,runpy
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
base=runpy.run_path(str(arcade/'tools/test_combat_core.py'))['c'].split('int main(')[0]
c=base+r'''
static uint32_t sounds;
void ArcadeLifeSound(uint8_t id){if(id==4 || id==8)sounds=0;sounds|=1u<<id;}
static unsigned bcd_byte(unsigned n){return (n/10)*16+n%10;}
static void init(unsigned round){
    memset(memory+0x8000,0,0x2000);ArcadeInitStage(round);ArcadeEnemiesInit();ArcadeRocksInit();ArcadeCombatInit();ArcadeLifeInit();ArcadeProgressInit();
}
static void sync_progress(void){
    sync_combat(48);
    memory[0x98f5]=arcade_rock_popup[1];memory[0x98f7]=arcade_popup[1];
    memory[0x8400]=0xf8;memory[0x840d]=memory[0x8627]=arcade_game_state[G_ROUND];memory[0x8402]=(arcade_progress[P_FLAGS]&P_BONUS_FIRST)?128:0;
    memory[0x87bf]=(arcade_progress[P_FLAGS]&P_BONUS_SECOND)?1:0;memory[0x87c0]=2;
    memory[0x862a]=memory[0x862b]=0;memory[0x862c]=2;
    memory[0x862d]=memory[0x862e]=0;memory[0x862f]=6;memory[0x85ac]=0;memory[0x85ad]=6;
    memory[0x840a]=arcade_life[L_RESERVES];memory[0x864a]=arcade_life[L_CAUSE];
    memory[0x8648]=!!(arcade_progress[P_FLAGS]&P_DIRT_HALF);
    memory[0x896c]=((arcade_progress[P_FLAGS]&P_EXIT_REQUEST)?1:0)|((arcade_progress[P_FLAGS]&P_EXIT_OPEN)?2:0)|8;
    memory[0x896d]=arcade_progress[P_ESCAPE_TIMER];
    word(0x8625,arcade_progress[P_CLOCK_LO]+256*arcade_progress[P_CLOCK_HI]);
    memory[0x8653]=arcade_game_state[G_ENEMY_TURBO];memory[0x8646]=arcade_game_state[G_STATUS];
    memory[0x87f0]=arcade_game_state[G_ESCAPE];memory[0x8656]=arcade_game_state[G_DUG];
    for(unsigned n=1;n<7;n++){
        unsigned a=0x8465+n*8;memory[a]=ArcadeRockX(n);memory[a+1]=ArcadeRockY(n);memory[a+2]=ArcadeRockFlags(n);
        memory[a+3]=ArcadeRockHit(n);memory[a+4]=ArcadeRockTimer(n);memory[0x983c+n*2]=ArcadeRockSprite(n);
    }
    sounds=0;memset(memory+0x9a80,0,32);
}
static void compare_progress(unsigned scenario){
    unsigned flags=arcade_progress[P_FLAGS];
    if(!!(memory[0x8402]&128)!=!!(flags&P_BONUS_FIRST) || !!(memory[0x87bf]&1)!=!!(flags&P_BONUS_SECOND)){
        fprintf(stderr,"progress %u bonus flags ROM=%u/%u C=%u\n",scenario,memory[0x8402],memory[0x87bf],flags);exit(1);
    }
    assert(memory[0x840a]==arcade_life[L_RESERVES]);
    assert(memory[0x8648]==!!(flags&P_DIRT_HALF));
    assert((memory[0x896c]&3)==(((flags&P_EXIT_REQUEST)?1:0)|((flags&P_EXIT_OPEN)?2:0)));
    assert(memory[0x896d]==arcade_progress[P_ESCAPE_TIMER]);
    if(memory[0x8625]+256*memory[0x8626]!=arcade_progress[P_CLOCK_LO]+256*arcade_progress[P_CLOCK_HI]){
        fprintf(stderr,"progress %u clock ROM=%u C=%u cause=%u round=%u\n",scenario,memory[0x8625]+256*memory[0x8626],arcade_progress[P_CLOCK_LO]+256*arcade_progress[P_CLOCK_HI],arcade_life[L_CAUSE],arcade_game_state[G_ROUND]);exit(1);
    }
    assert(memory[0x8653]==arcade_game_state[G_ENEMY_TURBO]);assert(memory[0x8646]==arcade_game_state[G_STATUS]);
    assert(memory[0x864a]==arcade_life[L_CAUSE]);assert(memory[0x87f0]==arcade_game_state[G_ESCAPE]);
    for(unsigned n=0;n<21;n++)assert(!!memory[0x9a80+n]==!!(sounds&(1u<<n)));
    unsigned score=bcd(memory[0x8414])+100*bcd(memory[0x8415])+10000*bcd(memory[0x8416]);
    assert(score==ArcadeScore()*10);
}
static unsigned fragment(unsigned start,unsigned a,unsigned b){
    z80ex_set_reg(cpu,regPC,start);z80ex_set_reg(cpu,regSP,0x8b7e);
    unsigned instructions=0;while(z80ex_get_reg(cpu,regPC)!=a && z80ex_get_reg(cpu,regPC)!=b){assert(instructions++<10000);z80ex_step(cpu);}calls++;
    return z80ex_get_reg(cpu,regPC);
}
static void model_tick(unsigned request,unsigned busy7,unsigned busy8){
    arcade_game_state[G_DUG]=arcade_game_state[G_SOUND_EVENTS]=0;
    if(ArcadeRoundWait(busy8)){ArcadeEscapeFrame();return;}
    ArcadeBonusFrame();
    if(arcade_life[L_PHASE]==LIFE_ACTIVE && !(arcade_game_state[G_FLAGS]&128))ArcadeRoundTimers();
    if(arcade_game_state[G_STATUS]&2){if(arcade_game_state[G_CRUSH_DELAY])arcade_game_state[G_CRUSH_DELAY]--;else arcade_game_state[G_FLAGS]|=128;}
    if(ArcadeLifeFrame(0)){ArcadeEscapeFrame();return;}
    if(!(arcade_game_state[G_STATUS]&1) && !(arcade_game_state[G_FLAGS]&128)){ArcadeCombatPlayer(request,0);ArcadePlayerTerrain();}
    ArcadeEscapeFrame();if(ArcadeRoundClear(busy7))return;
    if(!(arcade_game_state[G_FLAGS]&128) || (arcade_game_state[G_ESCAPE]&2)){ArcadeRocksFrame();ArcadeEnemiesFrame();}else arcade_game_state[G_ENEMY_PHASE]++;
    if(arcade_game_state[G_STATUS]&1)ArcadeHarpoonClearCable();else ArcadeHarpoonFrame(48);
    if(!(arcade_game_state[G_STATUS]&1))ArcadePlayerContact();
    ArcadeDirtScore();
}
int main(int argc,char**argv){
    assert(argc==3);char file[16];for(unsigned n=0;n<4;n++){snprintf(file,sizeof file,"dd1a.%u",n+1);load(argv[1],file,cpu0rom+n*4096,4096);}
    load(argv[1],"dd1a.5",cpu1rom,4096);load(argv[1],"dd1a.6",cpu1rom+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);memcpy(memory,cpu0rom,16384);
    for(unsigned scenario=0;scenario<40000;scenario++){
        init(1);unsigned score=(random32()>>8)%100000;ArcadeAddScore(score/2);ArcadeAddScore(score-score/2);
        arcade_progress[P_FLAGS]=(random32()>>16)&3;arcade_life[L_RESERVES]=random32()>>16;
        sync_progress();call(0x0c81);ArcadeBonusFrame();compare_progress(scenario);
    }
    puts("  40000 20K/60K bonus thresholds, reserve wrap, duplicate prevention and 900K guards match CPU0");
    for(unsigned scenario=0;scenario<30000;scenario++){
        init(1);unsigned score=(random32()>>8)%100000;ArcadeAddScore(score/2);ArcadeAddScore(score-score/2);
        arcade_progress[P_FLAGS]=(scenario&1)?P_DIRT_HALF:0;arcade_game_state[G_DUG]=(scenario%3)?4:0;
        arcade_game_state[G_Y]=random32()>>16;
        sync_progress();call(0x1d0d);ArcadeDirtScore();compare_progress(40000+scenario);
        assert((memory[0x8656]&4)==(arcade_game_state[G_DUG]&4));
    }
    puts("  30000 dirt half-awards, sky reset and six-digit score wraps match CPU0");
    memcpy(memory,cpu1rom,8192);
    for(unsigned scenario=0;scenario<30000;scenario++){
        init(1+scenario%255);unsigned clock=(random32()>>8)%5000;
        arcade_progress[P_CLOCK_LO]=clock;arcade_progress[P_CLOCK_HI]=clock>>8;
        arcade_life[L_CAUSE]=(random32()>>16)&49;
        for(unsigned n=0;n<8;n++)arcade_enemies[n*E_SIZE+E_CONTROL]=((random32()>>16)&1)?128:0;
        arcade_game_state[G_ESCAPE]=(random32()>>16)&3;
        sync_progress();call(0x1251);ArcadeRoundTimers();compare_progress(70000+scenario);
    }
    puts("  30000 hurry/expiry/remaining-enemy/round timer combinations match CPU1");
    for(unsigned scenario=0;scenario<30000;scenario++){
        init(1);arcade_progress[P_FLAGS]=((random32()>>16)&3)<<3;
        arcade_progress[P_ESCAPE_TIMER]=(random32()>>16)%32;arcade_game_state[G_ESCAPE]=(random32()>>16)&3;
        for(unsigned n=0;n<8;n++)arcade_enemies[n*E_SIZE+E_CONTROL]=((random32()>>16)&1)?128:0;
        ArcadeWriteTile(0x83a2,scenario%4==0?14:scenario%4==1?15:scenario%4==2?12:127);
        sync_progress();fragment(0x1967,0x19e3,0x19e3);ArcadeEscapeFrame();compare_progress(100000+scenario);
        assert(memory[0x83a1]==ArcadeReadTile(0x83a1));assert(memory[0x83a2]==ArcadeReadTile(0x83a2));
    }
    puts("  30000 last-enemy counts, 30-tick exit delay, latch and tunnel writes match CPU1");
    memcpy(memory,cpu0rom,16384);
    for(unsigned scenario=0;scenario<30000;scenario++){
        init(1);for(unsigned n=1;n<7;n++)ArcadeRockSet(n,96,255,0,0,0x1e);
        unsigned popup=scenario%13==0;
        if(popup){ArcadeRockSet(1,0,0x88,0,scenario%4,0x32);arcade_rock_popup[1]=160;}
        for(unsigned n=0;n<8;n++){
            uint8_t*e=arcade_enemies+n*E_SIZE;e[E_CONTROL]=((scenario&1)?128:((random32()>>16)&128))|64;
            e[E_SPRITE]=(scenario%7==0 && n==3)?0x82:0x20;
        }
        arcade_game_state[G_STATUS]=(scenario%11==0)?1:0;
        arcade_game_state[G_CRUSHING]=(scenario%17==0)?H_TETHER:0;
        unsigned bonus_busy=scenario%19==0;
        sync_progress();memory[0x98f5]=popup?160:0;memory[0x98f7]=0;memory[0x9a87]=bonus_busy;
        memory[0x9822]=(arcade_game_state[G_CRUSHING]&H_TETHER) && !(arcade_game_state[G_STATUS]&3)?8:2;
        unsigned end=fragment(0x0949,0x09e6,0x0a27);unsigned clear=ArcadeRoundClear(bonus_busy);
        assert(clear==(end==0x0a27));
        assert(memory[0x8401]==arcade_game_state[G_FLAGS]);assert(memory[0x840a]==arcade_life[L_RESERVES]);
        for(unsigned n=0;n<8;n++)assert(memory[0x8528+n*16]==ArcadeEnemyControl(arcade_enemies+n*E_SIZE));
        if(clear){assert(memory[0x9a88]==1 && (sounds&(1u<<8)));assert(arcade_progress[P_FLAGS]&P_ROUND_WAIT);}
    }
    puts("  30000 round-clear gates, pop/rock/bonus/pump waits and actor side effects match CPU0");
    for(unsigned scenario=0;scenario<1000;scenario++){
        init(1);for(unsigned n=1;n<7;n++)ArcadeRockSet(n,96,255,0,0,0x1e);
        for(unsigned n=0;n<8;n++){uint8_t*e=arcade_enemies+n*E_SIZE;e[E_CONTROL]=n<2?0:128;e[E_STATE]=n<2?128:0;e[E_SPRITE]=0x20;}
        ArcadeRockSet(1,160,0x88,0,4,0x32);sync_progress();memory[0x9822]=2;memory[0x98f5]=memory[0x98f7]=0;
        unsigned cleared=0;
        for(unsigned tick=0;tick<24;tick++){
            unsigned end=fragment(0x0949,0x09e6,0x0a27);unsigned done=ArcadeRoundClear(0);assert(done==(end==0x0a27));
            if(done){assert(tick==17);cleared=1;break;}
            if(!(tick&3)){z80ex_set_reg(cpu,regHL,0x846d);call(0x1f75);ArcadeRockStep(1);}
        }
        assert(cleared);
    }
    puts("  1000 final-rock-score trajectories wait through timer zero to the native removal field");
    for(unsigned round=1;round<=255;round++){
        init(round);ArcadeAddScore(12345);arcade_progress[P_FLAGS]=P_BONUS_FIRST|P_BONUS_SECOND|P_DIRT_HALF|P_ROUND_WAIT|P_ROUND_LOAD;
        arcade_life[L_RESERVES]=4;arcade_game_state[G_TIME_0]=171;
        sync_progress();call(0x19a3);unsigned next=memory[0x840d];ArcadeLoadNextRound();
        assert(arcade_game_state[G_ROUND]==next);assert(ArcadeScore()==12345);assert(arcade_life[L_RESERVES]==4);
        assert(arcade_game_state[G_TIME_0]==171);assert((arcade_progress[P_FLAGS]&7)==7);
        if(next){assert(arcade_life[L_PHASE]==LIFE_SPAWN);ArcadeLifeFrame(0);assert(arcade_life[L_RESERVES]==3);}
        else assert(arcade_life[L_PHASE]==LIFE_FINISHED);
    }
    puts("  255 round-counter advances preserve score, lives, bonus flags and field-clock phase");
    FILE*vectors=fopen(argv[2],"w");assert(vectors);fputs("[",vectors);unsigned total=0;
    for(unsigned which=0;which<6;which++){
        init(which==4?24:1);if(which!=5)for(unsigned n=0;n<1008;n++)ArcadeWriteTile(visible[n],12);
        for(unsigned n=1;n<7;n++)ArcadeRockSet(n,96,255,0,0,0x1e);
        for(unsigned n=0;n<8;n++){uint8_t*e=arcade_enemies+n*E_SIZE;e[E_CONTROL]=128;e[E_X]=e[E_Y]=0;}
        for(unsigned n=0;n<6;n++)arcade_game_state[G_ENEMY_SPEEDS+n]=0;
        arcade_game_state[G_ENEMY_SPEED]=0;
        uint8_t*e=arcade_enemies;e[E_CONTROL]=0;e[E_X]=49;e[E_Y]=64;e[E_DIR]=0;
        if(which==0)ArcadeAddScore(1999);
        if(which==1){ArcadeEnemyDifficulty(0);e[E_X]=49;e[E_Y]=24;}
        if(which==2){e[E_CONTROL]=128;e[E_STATE]=32;e[E_SPRITE]=0x82;arcade_inflate[0]=22;arcade_game_state[G_CRUSHING]=H_TETHER|H_POP;ArcadeAddScore(1234);}
        if(which==3){
            e[E_STATE]=128;e[E_CONTROL]=0;arcade_enemies[E_SIZE+E_STATE]=128;arcade_enemies[E_SIZE+E_CONTROL]=0;
            ArcadeRockSet(1,160,0x88,0,4,0x32);ArcadeAddScore(1990);
        }
        if(which>=4){for(unsigned n=0;n<8;n++){e=arcade_enemies+n*E_SIZE;e[E_CONTROL]=0;e[E_X]=17+n*16;e[E_Y]=64;} }
        fprintf(vectors,"%s{\"case\":%u,\"round\":%u,\"state\":",which?",":"",which,arcade_game_state[G_ROUND]);json_bytes(vectors,arcade_game_state,54);
        fputs(",\"enemies\":",vectors);json_bytes(vectors,arcade_enemies,88);fputs(",\"rocks\":",vectors);json_bytes(vectors,arcade_rocks,18);
        fputs(",\"popup\":",vectors);json_bytes(vectors,arcade_popup,5);fputs(",\"rock_popup\":",vectors);json_bytes(vectors,arcade_rock_popup,3);
        fputs(",\"inflate\":",vectors);json_bytes(vectors,arcade_inflate,8);fputs(",\"life\":",vectors);json_bytes(vectors,arcade_life,4);
        fputs(",\"progress\":",vectors);json_bytes(vectors,arcade_progress,4);fputs(",\"vram\":",vectors);json_bytes(vectors,vram,1008);fputs(",\"fields\":[",vectors);
        unsigned wait=0,fields=which==0?96:which==4?300:256;
        for(unsigned field=0;field<fields;field++){
            unsigned patch=which==0 && field==1?2000:which==0 && field==30?6000:0;
            if(patch){arcade_game_state[G_SCORE_LO]=patch;arcade_game_state[G_SCORE_HI]=patch>>8;ArcadeLifeScoreChanged();}
            unsigned busy7=which==3 && field<12,busy8=!!(arcade_progress[P_FLAGS]&P_ROUND_WAIT) && wait++<12;
            unsigned request=which==5?(field<64?4:field<128?2:field<192?0:6):8;
            unsigned pad=request==4?32:request==2?128:request==0?16:request==6?64:0;
            unsigned ticks=ArcadeGameTicks();while(ticks--)model_tick(request,busy7,busy8);
            fprintf(vectors,"%s{\"pad\":%u,\"score_patch\":%u,\"busy7\":%u,\"busy8\":%u,\"state\":",field?",":"",pad,patch,busy7,busy8);json_bytes(vectors,arcade_game_state,54);
            fputs(",\"enemies\":",vectors);json_bytes(vectors,arcade_enemies,88);fputs(",\"rocks\":",vectors);json_bytes(vectors,arcade_rocks,18);
            fputs(",\"popup\":",vectors);json_bytes(vectors,arcade_popup,5);fputs(",\"rock_popup\":",vectors);json_bytes(vectors,arcade_rock_popup,3);
        fputs(",\"inflate\":",vectors);json_bytes(vectors,arcade_inflate,8);fputs(",\"life\":",vectors);json_bytes(vectors,arcade_life,4);
            fputs(",\"progress\":",vectors);json_bytes(vectors,arcade_progress,4);fputs("}",vectors);total++;
            if(arcade_progress[P_FLAGS]&P_ROUND_LOAD)break;
        }
        if(which==1 || which==2 || which==3)assert(arcade_progress[P_FLAGS]&P_ROUND_LOAD);
        if(which==0)assert(arcade_life[L_RESERVES]==4);
        if(which==4)assert(arcade_game_state[G_STATUS]&8);
        fputs("]}",vectors);
    }
    fputs("]\n",vectors);fclose(vectors);z80ex_destroy(cpu);
    printf("Arcade progression: PASS (%u original Z80 executions; %u AVR field vectors saved)\n",calls,total);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'progress_oracle.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-DDD_GAME_HOST','-DDD_GAME_COMBAT','-DDD_GAME_ROCKS','-DDD_GAME_LIFE','-DDD_GAME_PROGRESS','-I'+str(arcade),'-I'+str(prefix/'include'),str(path),*[str(arcade/name) for name in ('game_core.c','enemy_core.c','rock_core.c','combat_core.c','life_core.c','progress_core.c')],'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/progress-vectors.json')],check=True)
