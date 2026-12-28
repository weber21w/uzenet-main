#!/usr/bin/env python3
"""Native-ROM oracle for contact/fire damage, death and same-round respawning."""
from pathlib import Path
import subprocess,tempfile,runpy
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
base=runpy.run_path(str(arcade/'tools/test_game_core.py'))['c'].split('int main(')[0]
c=base+r'''
static const unsigned offsets[]={0,1,3,4,5,8,9,11,6,14,15};
static uint32_t sounds;
void ArcadeLifeSound(uint8_t id){if(id==4)sounds=0;sounds|=1u<<id;}
static void json_bytes(FILE*f,const uint8_t*p,unsigned count){fputs("[",f);for(unsigned n=0;n<count;n++)fprintf(f,"%s%u",n?",":"",p[n]);fputs("]",f);}
static void sync(void){
    memory[0x8400]=0xf8;memory[0x8401]=arcade_game_state[G_FLAGS];
    memory[0x8402]=arcade_life[L_PHASE]==LIFE_POST?1:0;
    memory[0x8403]=(arcade_game_state[G_CRUSHING]&H_TETHER?4:0)|(arcade_game_state[G_CRUSHING]&H_PUMP_POSE?8:0);
    memory[0x8404]=(arcade_game_state[G_CRUSHING]&H_POP?64:0);
    memory[0x840a]=arcade_life[L_RESERVES];memory[0x840d]=memory[0x8627]=arcade_game_state[G_ROUND];
    memory[0x8646]=arcade_game_state[G_STATUS];memory[0x8647]=arcade_game_state[G_CRUSH_DELAY];
    memory[0x861c]=arcade_life[L_TIMER];memory[0x864a]=arcade_life[L_CAUSE];
    memory[0x85ae]=arcade_game_state[G_DIR];memory[0x98a2]=arcade_game_state[G_X];memory[0x98a3]=arcade_game_state[G_Y];
    memory[0x9822]=arcade_game_state[G_ANIM];memory[0x87f0]=arcade_game_state[G_ESCAPE];memory[0x896f]=1;
    memory[0x8656]=arcade_game_state[G_DUG];
    for(unsigned n=0;n<8;n++){
        uint8_t*e=arcade_enemies+n*E_SIZE;unsigned a=0x8525+n*16;
        for(unsigned k=0;k<E_SIZE;k++)memory[a+offsets[k]]=ArcadeEnemyNative(e,k);
        memory[a+2]=e[E_FLAGS2];memory[a+12]=arcade_inflate[n];memory[a+13]=(e[E_CONTROL]&4)?2:0;
    }
    for(unsigned n=1;n<7;n++){
        unsigned a=0x8465+n*8;memory[a]=ArcadeRockX(n);memory[a+1]=ArcadeRockY(n);memory[a+2]=ArcadeRockFlags(n);
        memory[a+3]=ArcadeRockHit(n);memory[a+4]=ArcadeRockTimer(n);memory[0x983c+n*2]=ArcadeRockSprite(n);
    }
    for(unsigned n=0;n<1008;n++)memory[visible[n]]=ArcadeReadTile(visible[n]);
    sounds=0;memset(memory+0x9a80,0,32);
}
static void compare(unsigned scenario){
    unsigned addr[]={0x8401,0x8646,0x98a2,0x98a3,0x9822,0x861c,0x864a};
    unsigned actual[]={arcade_game_state[G_FLAGS],arcade_game_state[G_STATUS],arcade_game_state[G_X],arcade_game_state[G_Y],arcade_game_state[G_ANIM],arcade_life[L_TIMER],arcade_life[L_CAUSE]};
    if(arcade_life[L_PHASE]>=LIFE_GAME_OVER)addr[5]=0x861e;
    for(unsigned n=0;n<7;n++)if(memory[addr[n]]!=actual[n]){fprintf(stderr,"life %u address %04x ROM=%02x C=%02x\n",scenario,addr[n],memory[addr[n]],actual[n]);exit(1);}
    for(unsigned slot=0;slot<8;slot++){
        uint8_t*e=arcade_enemies+slot*E_SIZE;unsigned a=0x8525+slot*16;
        for(unsigned n=0;n<E_SIZE;n++)if(memory[a+offsets[n]]!=ArcadeEnemyNative(e,n)){
            fprintf(stderr,"life %u enemy %u byte %u ROM=%02x C=%02x\n",scenario,slot,n,memory[a+offsets[n]],ArcadeEnemyNative(e,n));exit(1);
        }
        assert(memory[a+2]==e[E_FLAGS2]);assert(((memory[a+13]&2)!=0)==((e[E_CONTROL]&4)!=0));
    }
    for(unsigned n=0;n<21;n++)assert(!!memory[0x9a80+n]==!!(sounds&(1u<<n)));
}
static void fragment(unsigned start,unsigned stop){
    z80ex_set_reg(cpu,regPC,start);z80ex_set_reg(cpu,regSP,0x8b7e);
    unsigned instructions=0;while(z80ex_get_reg(cpu,regPC)!=stop){assert(instructions++<10000);z80ex_step(cpu);}calls++;
}
static void init(unsigned round){
    memset(memory+0x8000,0,0x2000);ArcadeInitStage(round);ArcadeEnemiesInit();ArcadeRocksInit();ArcadeCombatInit();ArcadeLifeInit();
}
int main(int argc,char**argv){
    assert(argc==3);char file[16];for(unsigned n=0;n<4;n++){snprintf(file,sizeof file,"dd1a.%u",n+1);load(argv[1],file,cpu0rom+n*4096,4096);}
    load(argv[1],"dd1a.5",cpu1rom,4096);load(argv[1],"dd1a.6",cpu1rom+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);memcpy(memory,cpu0rom,16384);
    for(unsigned scenario=0;scenario<40000;scenario++){
        init(1);arcade_game_state[G_X]=random32()>>16;arcade_game_state[G_Y]=random32()>>16;
        arcade_game_state[G_DIR]=(random32()>>16)&7;arcade_game_state[G_FLAGS]|=(scenario%5==0?128:0);
        arcade_life[L_TIMER]=random32()>>16;
        for(unsigned slot=0;slot<8;slot++){
            uint8_t*e=arcade_enemies+slot*E_SIZE;e[E_X]=arcade_game_state[G_X]+((random32()>>16)%33)-16;e[E_Y]=arcade_game_state[G_Y]+((random32()>>16)%33)-16;
            e[E_STATE]=random32()>>16;
        }
        sync();call(0x134e);ArcadePlayerContact();compare(scenario);
    }
    puts("  40000 contact/ghost/inflated/removed/dead/slot-order hit tests match CPU0");
    for(unsigned scenario=0;scenario<40000;scenario++){
        init(1);arcade_game_state[G_X]=random32()>>16;arcade_game_state[G_Y]=random32()>>16;
        arcade_game_state[G_DIR]=(random32()>>16)&7;
        unsigned x=(arcade_game_state[G_X]+((random32()>>16)%33)-16)&255,y=(arcade_game_state[G_Y]+((random32()>>16)%33)-16)&255;
        sync();memory[0x98a4]=x;memory[0x98a5]=y;z80ex_set_reg(cpu,regIX,0x98a4);z80ex_set_reg(cpu,regIY,0x98a5);
        call(0x155f);ArcadePlayerFireHit(x,y);compare(40000+scenario);
    }
    puts("  40000 flame hitbox boundary/wrap tests match CPU0");
    for(unsigned scenario=0;scenario<10000;scenario++){
        init(1);unsigned slot=4+(scenario&3);uint8_t*e=arcade_enemies+slot*E_SIZE;
        e[E_STATE]=1;e[E_FLAGS]=64;e[E_X]=81;e[E_Y]=128;e[E_DIR]=(scenario&4)?2:6;
        ArcadeEnemySetRange(e,scenario%3);e[E_TIMER]=1+scenario%14;
        arcade_game_state[G_X]=e[E_X]+((random32()>>16)%129)-64;arcade_game_state[G_Y]=e[E_Y]+((random32()>>16)%33)-16;
        sync();unsigned a=0x8525+slot*16;word(0x85f6,a);word(0x861a,a+15);memory[0x8629]=8-slot;
        word(0x8b7c,0);word(0x8b7e,65535);z80ex_set_reg(cpu,regSP,0x8b7c);z80ex_set_reg(cpu,regPC,0x2aa4);
        unsigned instructions=0;while(z80ex_get_reg(cpu,regPC)!=65535){assert(instructions++<10000);z80ex_step(cpu);}calls++;
        ArcadeEnemyFireTick(e);compare(80000+scenario);
        /* The native renderer writes distinct codes for every growth stage,
         * not a repeated tip. Check its graphics registers as well as hits. */
        unsigned length=ArcadeEnemyFireLength(slot),spr=memory[0x8627]+256u*memory[0x8628];
        if(length){
            unsigned first=length==1?0x2c:length==2?0x2d:0x2f;
            for(unsigned part=0;part<3;part++){
                assert(memory[spr+part*2]==(part<length?first+part:0x32));
                if(part<length){
                    assert(memory[spr+part*2+1]==5);
                    unsigned offset=spr-0x9824+part*2;
                    assert(memory[0x98a4+offset]==(uint8_t)(e[E_X]+((e[E_DIR]&7)==2?16:-16)*(int)(part+1)));
                    assert(memory[0x98a5+offset]==e[E_Y]);
                    assert(memory[0x9924+offset]==((e[E_DIR]&7)==2?0:2));
                }
            }
        }
    }
    puts("  10000 growing/retracting/expiring fire updates, native graphic codes/CLUT/positions/flips and sound requests match CPU0");
    for(unsigned scenario=0;scenario<20000;scenario++){
        init(1);arcade_game_state[G_FLAGS]=128|(random32()>>16&31);arcade_game_state[G_DIR]=(random32()>>16)&7;
        arcade_game_state[G_STATUS]=(scenario&1)?3:0;arcade_game_state[G_ANIM]=(scenario&1)?0x1c:0x4c;
        arcade_life[L_TIMER]=1+(random32()>>16)%255;
        for(unsigned slot=0;slot<8;slot++){uint8_t*e=arcade_enemies+slot*E_SIZE;e[E_FLAGS]=random32()>>16;e[E_CONTROL]|=4;}
        sync();fragment(0x0670,0x0a27);assert(ArcadeLifeFrame(0));compare(90000+scenario);
        assert((memory[0x8656]&8)==(arcade_game_state[G_DUG]&8));
    }
    puts("  20000 normal/crushed death animation and cleanup fields match CPU0");
    for(unsigned scenario=0;scenario<5000;scenario++){
        init(1+scenario%255);
        for(unsigned n=0;n<8;n++)if(random32()&1){arcade_enemies[n*E_SIZE+E_CONTROL]|=128;arcade_enemies[n*E_SIZE+E_X]=arcade_enemies[n*E_SIZE+E_Y]=0;}
        for(unsigned n=1;n<7;n++)if(ArcadeSpawn(1,n)){
            unsigned mode=(random32()>>16)%3;
            ArcadeRockSet(n,mode==1?0:96,mode==1?17:mode==2?2:0,0,mode==2?12:0,mode==1?0x32:0x1f);
        }
        arcade_life[L_PHASE]=LIFE_RESTAGE;sync();
        call(0x19f7);call(0x1a39);call(0x1a94);call(0x1a73);call(0x1ac6);ArcadeLifeFrame(0);
        for(unsigned n=0;n<8;n++)for(unsigned k=0;k<E_SIZE;k++)assert(memory[0x8525+n*16+offsets[k]]==ArcadeEnemyNative(arcade_enemies+n*E_SIZE,k));
        for(unsigned n=1;n<7;n++)assert(memory[0x8465+n*8]==ArcadeRockX(n) && memory[0x8466+n*8]==ArcadeRockY(n) && memory[0x8467+n*8]==ArcadeRockFlags(n));
        sync();memory[0x8785]=1;fragment(0x04e0,0x0a27);ArcadeLifeFrame(0);
        assert(memory[0x840a]==arcade_life[L_RESERVES]);
        assert(memory[0x98a2]==arcade_game_state[G_X] && memory[0x98a3]==arcade_game_state[G_Y]);
        assert(memory[0x8401]==arcade_game_state[G_FLAGS]);
        for(unsigned n=0;n<8;n++)assert(memory[0x864b+n]==arcade_game_state[G_ENEMY_TURNS+n]);
        fragment(0x05c7,0x0a27);ArcadeLifeFrame(0);
        assert(memory[0x85d5]==arcade_life[L_TIMER] && memory[0x8401]==arcade_game_state[G_FLAGS]);
        if(scenario<8)for(unsigned t=120;t;t--){fragment(0x05c7,0x0a27);assert(ArcadeLifeFrame(0));assert(memory[0x85d5]==arcade_life[L_TIMER]);}
    }
    puts("  5000 same-round restages, preserved enemy/rock removals, life decrements and ready setups match CPU0");
    for(unsigned scenario=0;scenario<10000;scenario++){
        init(1);arcade_life[L_PHASE]=LIFE_GAME_OVER;arcade_life[L_TIMER]=1+scenario%65;
        unsigned busy=(scenario&1);memory[0x8402]=17;memory[0x861e]=arcade_life[L_TIMER];memory[0x9a83]=busy;
        fragment(0x08b0,0x0a27);ArcadeLifeFrame(busy);assert(memory[0x861e]==arcade_life[L_TIMER]);
    }
    puts("  10000 game-over countdown and sound-completion waits match CPU0");
    for(unsigned scenario=0;scenario<10000;scenario++){
        init(1);unsigned slot=1+scenario%6;
        ArcadeRockSet(slot,160,0x88,0,4,0x32);
        arcade_game_state[G_FLAGS]=(scenario&1)?144:16;
        arcade_game_state[G_STATUS]=(scenario&2)?1:0;
        arcade_life[L_TIMER]=random32()>>16;
        sync();z80ex_set_reg(cpu,regHL,0x8465+slot*8);call(0x1f75);ArcadeRockStep(slot);
        assert(memory[0x861c]==200 && arcade_life[L_TIMER]==200);
        assert(memory[0x8646]==arcade_game_state[G_STATUS]);
    }
    puts("  10000 rock-shatter/death timer handoffs match CPU0, including an existing death");
    FILE*vectors=fopen(argv[2],"w");assert(vectors);fputs("[",vectors);
    for(unsigned which=0;which<5;which++){
        init(1);for(unsigned n=0;n<1008;n++)ArcadeWriteTile(visible[n],12);
        for(unsigned n=0;n<8;n++){arcade_enemies[n*E_SIZE+E_CONTROL]|=128;arcade_enemies[n*E_SIZE+E_X]=arcade_enemies[n*E_SIZE+E_Y]=0;}
        for(unsigned n=1;n<7;n++)ArcadeRockSet(n,96,255,0,0,0x1e);
        uint8_t*e=arcade_enemies;e[E_CONTROL]=0;e[E_X]=113;e[E_Y]=128;e[E_STATE]=which==1?2:0;
        if(which==2){e[E_CONTROL]=128;e[E_X]=0;arcade_game_state[G_STATUS]=3;arcade_game_state[G_CRUSH_DELAY]=0;arcade_game_state[G_ANIM]=0x1c;arcade_life[L_TIMER]=200;}
        if(which==3)arcade_life[L_RESERVES]=0;
        if(which==4){
            e[E_CONTROL]=128;e[E_X]=e[E_Y]=0;e=arcade_enemies+4*E_SIZE;
            e[E_CONTROL]=0;e[E_STATE]=1;e[E_X]=81;e[E_Y]=128;e[E_DIR]=2;e[E_FLAGS]=64;e[E_TIMER]=5;
            arcade_game_state[G_ENEMY_SPEEDS+3]=255;
        }
        sync();
        fprintf(vectors,"%s{\"case\":%u,\"state\":",which?",":"",which);json_bytes(vectors,arcade_game_state,54);
        fputs(",\"enemies\":",vectors);json_bytes(vectors,arcade_enemies,88);fputs(",\"rocks\":",vectors);json_bytes(vectors,arcade_rocks,18);
        fputs(",\"life\":",vectors);json_bytes(vectors,arcade_life,4);fputs(",\"vram\":",vectors);json_bytes(vectors,vram,1008);fputs(",\"fields\":[",vectors);
        unsigned phase=0;
        for(unsigned field=0;field<400;field++){
            unsigned ticks=ArcadeGameTicks();
            while(ticks--){
                unsigned ready=arcade_life[L_PHASE]==LIFE_READY;
                arcade_game_state[G_DUG]=arcade_game_state[G_SOUND_EVENTS]=0;sounds=0;memset(memory+0x9a80,0,32);
                if(arcade_game_state[G_STATUS]&2){
                    fragment(0x0634,0x0654);
                    if(arcade_game_state[G_CRUSH_DELAY])arcade_game_state[G_CRUSH_DELAY]--;else arcade_game_state[G_FLAGS]|=128;
                }
                if(arcade_life[L_PHASE]<=LIFE_POST && (arcade_game_state[G_FLAGS]&128)){
                    fragment(0x0670,0x0a27);ArcadeLifeFrame(0);compare(120000+field);
                }else if(arcade_life[L_PHASE]==LIFE_RESTAGE){
                    call(0x19f7);call(0x1a39);call(0x1a94);call(0x1a73);call(0x1ac6);ArcadeLifeFrame(0);
                    for(unsigned n=0;n<8;n++)for(unsigned k=0;k<E_SIZE;k++)assert(memory[0x8525+n*16+offsets[k]]==ArcadeEnemyNative(arcade_enemies+n*E_SIZE,k));
                }else if(ArcadeLifeFrame(0)){
                    sync();
                }else{
                    if(!ready){ArcadeCombatPlayer(8,0);}ArcadePlayerTerrain();ArcadeRocksFrame();ArcadeEnemiesFrame();ArcadeHarpoonFrame(48);
                    sync();call(0x134e);ArcadePlayerContact();compare(130000+field);
                }
            }
            fprintf(vectors,"%s{\"state\":",field?",":"");json_bytes(vectors,arcade_game_state,54);
            fputs(",\"enemies\":",vectors);json_bytes(vectors,arcade_enemies,88);fputs(",\"rocks\":",vectors);json_bytes(vectors,arcade_rocks,18);
            fputs(",\"life\":",vectors);json_bytes(vectors,arcade_life,4);fputs("}",vectors);
        }
        fputs("]}",vectors);
    }
    fputs("]\n",vectors);fclose(vectors);z80ex_destroy(cpu);
    printf("Arcade life core: PASS (%u original Z80 routine/fragment executions; 2000 AVR field vectors saved)\n",calls);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'life_oracle.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-DDD_GAME_HOST','-DDD_GAME_COMBAT','-DDD_GAME_ROCKS','-DDD_GAME_LIFE','-I'+str(arcade),'-I'+str(prefix/'include'),str(path),*[str(arcade/name) for name in ('game_core.c','enemy_core.c','rock_core.c','combat_core.c','life_core.c')],'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/life-vectors.json')],check=True)
