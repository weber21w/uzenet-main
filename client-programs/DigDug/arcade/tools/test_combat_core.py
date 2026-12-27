#!/usr/bin/env python3
"""Differential tests against the supplied Namco rev-2 Z80 combat routines."""
from pathlib import Path
import subprocess,tempfile,runpy
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
base=runpy.run_path(str(arcade/'tools/test_game_core.py'))['c'].split('int main(')[0]
base=base.replace('return memory[a];','return (a>=0x7000 && a<0x8000)?255:memory[a];')
base=base.replace('memory[a]=v;','if(a>=0x4000)memory[a]=v;')
c=base+r'''
static const unsigned offsets[]={0,1,3,4,5,8,9,11,6,14,15};
static unsigned bcd(unsigned b){return (b>>4)*10+(b&15);}
static void json_bytes(FILE*f,const uint8_t*p,unsigned count){fputs("[",f);for(unsigned n=0;n<count;n++)fprintf(f,"%s%u",n?",":"",p[n]);fputs("]",f);}
static void sync_combat(unsigned buttons){
    memory[0x8400]=0;memory[0x8401]=arcade_game_state[G_FLAGS];
    unsigned f=arcade_game_state[G_CRUSHING];
    memory[0x8403]=((f&H_TETHER)?4:0)|((f&H_PUMP_POSE)?8:0);
    memory[0x8404]=((f&H_AUTO)?4:0)|((f&H_POP)?64:0);
    memory[0x863e]=arcade_game_state[H_TIMER];memory[0x8641]=arcade_game_state[H_COUNTER];
    memory[0x879f]=arcade_game_state[H_CANCEL];memory[0x87e4]=ArcadeShotDirection();
    unsigned hook=ArcadeHook();memory[0x879e]=hook?9-hook:0;word(0x87c8,hook?0x8525+(hook-1)*16:0x8525);
    memory[0x85ae]=arcade_game_state[G_DIR];memory[0x85af]=arcade_game_state[G_PREVIOUS];
    memory[0x98a2]=arcade_game_state[G_X];memory[0x98a3]=arcade_game_state[G_Y];
    memory[0x840f]=arcade_game_state[G_ROUND]>15?15:arcade_game_state[G_ROUND];
    memory[0x8410]=ArcadeDifficultyStep();memory[0x85b0]=buttons|8;memory[0x8657]=0;
    memory[0x9806]=(ArcadeShotDirection()&2)?0x36:0x34;
    memory[0x9922]=memory[0x9906]=ArcadeShotDirection()==6?2:ArcadeShotDirection()==4?1:0;
    for(unsigned n=0;n<8;n++)memory[0x9882+n]=ArcadeHarpoonCoordinate(n/2,n&1);
    for(unsigned slot=0;slot<8;slot++){
        uint8_t*e=arcade_enemies+slot*E_SIZE;unsigned a=0x8525+slot*16;
        for(unsigned n=0;n<E_SIZE;n++)memory[a+offsets[n]]=ArcadeEnemyNative(e,n);
        memory[a+2]=e[E_FLAGS2];memory[a+10]=arcade_game_state[G_ENEMY_ANIM+slot];memory[a+12]=arcade_inflate[slot];
        memory[a+13]=(e[E_CONTROL]&4)?2:0;
    }
    memory[0x83c0]=0x8e;memory[0x83c1]=memory[0x83e1]=127;
    for(unsigned n=0;n<1008;n++)memory[visible[n]]=ArcadeReadTile(visible[n]);
    memory[0x9a8f]=memory[0x9a90]=memory[0x9a8b]=0;arcade_game_state[G_SOUND_EVENTS]=0;
    memset(memory+0x8414,0,3);memset(memory+0x89ef,0,4);
    unsigned points=ArcadeScore()*10;
    for(unsigned n=0;n<3;n++){unsigned digit=points%100;memory[0x8414+n]=(digit/10)*16+digit%10;points/=100;}
}
static void compare(unsigned scenario,unsigned coords){
    unsigned f=arcade_game_state[G_CRUSHING],native3=memory[0x8403]&12,native4=memory[0x8404]&68;
    unsigned c3=((f&H_TETHER)?4:0)|((f&H_PUMP_POSE)?8:0),c4=((f&H_AUTO)?4:0)|((f&H_POP)?64:0);
    if(native3!=c3 || native4!=c4 || memory[0x863e]!=arcade_game_state[H_TIMER] || memory[0x8641]!=arcade_game_state[H_COUNTER]){
        fprintf(stderr,"combat %u flags %02x/%02x C %02x/%02x timer %u/%u counter %u/%u\n",scenario,native3,native4,c3,c4,memory[0x863e],arcade_game_state[H_TIMER],memory[0x8641],arcade_game_state[H_COUNTER]);exit(1);
    }
    assert(memory[0x8401]==arcade_game_state[G_FLAGS]);
    assert(memory[0x879e]==(ArcadeHook()?9-ArcadeHook():0));
    assert(memory[0x8410]==ArcadeDifficultyStep());
    if(coords)for(unsigned n=0;n<8;n++)if(memory[0x9882+n]!=ArcadeHarpoonCoordinate(n/2,n&1)){
        fprintf(stderr,"combat %u cable %u Z80=%u C=%u timer=%u visible=%u\n",scenario,n,memory[0x9882+n],ArcadeHarpoonCoordinate(n/2,n&1),arcade_game_state[H_TIMER],arcade_game_state[G_DIFFICULTY]&8);exit(1);
    }
    for(unsigned slot=0;slot<8;slot++){
        uint8_t*e=arcade_enemies+slot*E_SIZE;unsigned a=0x8525+slot*16;
        for(unsigned n=0;n<E_SIZE;n++)if(memory[a+offsets[n]]!=ArcadeEnemyNative(e,n)){
            fprintf(stderr,"combat %u enemy %u field %u Z80=%u C=%u\n",scenario,slot,n,memory[a+offsets[n]],ArcadeEnemyNative(e,n));exit(1);
        }
        if(memory[a+2]!=e[E_FLAGS2] || memory[a+12]!=arcade_inflate[slot]){
            fprintf(stderr,"combat %u enemy %u flags2 %02x/%02x timer %u/%u\n",scenario,slot,memory[a+2],e[E_FLAGS2],memory[a+12],arcade_inflate[slot]);exit(1);
        }
    }
    unsigned score=bcd(memory[0x8414])+bcd(memory[0x8415])*100+bcd(memory[0x8416])*10000;
    if(score!=ArcadeScore()*10){fprintf(stderr,"combat %u score Z80=%u C=%u\n",scenario,score,(unsigned)ArcadeScore()*10);exit(1);}
    unsigned sound=(memory[0x9a8f]?SOUND_SHOT:0)|(memory[0x9a90]?SOUND_PUMP:0)|(memory[0x9a8b]?SOUND_POP:0);
    assert(sound==(arcade_game_state[G_SOUND_EVENTS]&56));
}
int main(int argc,char**argv){
    assert(argc==3);char file[16];for(unsigned n=0;n<4;n++){snprintf(file,sizeof file,"dd1a.%u",n+1);load(argv[1],file,cpu0rom+n*4096,4096);}
    load(argv[1],"dd1a.5",cpu1rom,4096);load(argv[1],"dd1a.6",cpu1rom+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);memcpy(memory,cpu0rom,16384);
    for(unsigned large=0;large<2;large++)for(unsigned dir=0;dir<8;dir+=2)for(unsigned x=0;x<256;x++)for(unsigned y=0;y<256;y++){
        z80ex_set_reg(cpu,regHL,x|(y<<8));z80ex_set_reg(cpu,regDE,113|(128<<8));z80ex_set_reg(cpu,regBC,dir);
        call(large?0x11a1:0x1177);
        assert((z80ex_get_reg(cpu,regAF)&1)==ArcadeHarpoonHit(x,y,113,128,dir,large));
    }
    puts("  524288 wrapped directional normal/inflated hitboxes match CPU0");
    for(unsigned scenario=0;scenario<30000;scenario++){
        memset(memory+0x8000,0,0x2000);ArcadeInitStage(1+scenario%255);ArcadeEnemiesInit();ArcadeCombatInit();
        arcade_game_state[G_X]=17+2*((random32()>>16)%105);arcade_game_state[G_Y]=8+2*((random32()>>16)%117);
        unsigned dir=((random32()>>16)&3)*2;arcade_game_state[G_DIR]=dir;arcade_game_state[G_CRUSHING]=dir<<5;
        arcade_game_state[H_TIMER]=2*((random32()>>16)%26);arcade_game_state[G_DIFFICULTY]|=8;
        unsigned buttons=((random32()>>16)&3)<<4;
        if(scenario%3==0){arcade_game_state[G_CRUSHING]|=H_TETHER;arcade_game_state[G_ROCK_KILLS]=16;}
        else if(scenario%3==1)arcade_game_state[G_FLAGS]|=8;
        if(scenario%5==0)arcade_game_state[G_CRUSHING]|=H_AUTO;
        if(scenario%11==0)arcade_game_state[G_CRUSHING]|=H_POP;
        arcade_game_state[H_COUNTER]=random32()>>16;
        if(scenario%4==0)arcade_game_state[G_FLAGS]|=128;
        for(unsigned n=0;n<1008;n++)ArcadeWriteTile(visible[n],scenario%2?12:codes[(random32()>>16)%20]);
        const uint8_t states[]={0,1,2,3,4,5,6,7,8,9,16,17,32,33,128,129};
        for(unsigned slot=0;slot<8;slot++){
            uint8_t*e=arcade_enemies+slot*E_SIZE;
            e[E_STATE]=states[(random32()>>16)%16];e[E_FLAGS2]=(random32()>>16)&49;
            e[E_CONTROL]=((random32()>>16)&1)?128:0;
            e[E_X]=arcade_game_state[G_X]+((random32()>>16)%65)-32;e[E_Y]=arcade_game_state[G_Y]+((random32()>>16)%65)-32;
            e[E_SPRITE]=(e[E_STATE]&24)?0x80:0x20;arcade_inflate[slot]=random32()>>16;
        }
        sync_combat(buttons);call(0x0da2);ArcadeHarpoonFrame(buttons);compare(scenario,1);
    }
    puts("  30000 harpoon launch/extension/dirt/hit/pump states match CPU0");
    for(unsigned scenario=0;scenario<30000;scenario++){
        memset(memory+0x8000,0,0x2000);ArcadeInitStage(1+scenario%255);ArcadeEnemiesInit();ArcadeCombatInit();
        unsigned slot=scenario&7,base=0x8525+slot*16;uint8_t*e=arcade_enemies+slot*E_SIZE;
        const uint8_t states[]={4,5,6,7,8,9,10,11,16,17,18,19,32,33,128,129};
        e[E_STATE]=states[(random32()>>16)%16];e[E_FLAGS2]=(random32()>>16)&49;
        e[E_X]=random32()>>16;e[E_Y]=random32()>>16;e[E_SPRITE]=0x20;
        arcade_inflate[slot]=(random32()>>16)%64;
        arcade_game_state[G_ROCK_KILLS]=(slot+1)<<4;arcade_game_state[G_CRUSHING]=H_TETHER|H_AUTO;
        arcade_game_state[G_DIFFICULTY]|=8;arcade_game_state[H_TIMER]=30;
        sync_combat(16);memory[0x879d]=8-slot;
        z80ex_set_reg(cpu,regHL,base);call(0x2339);ArcadeEnemyUpdate(slot);compare(30000+scenario,1);
    }
    puts("  30000 inflation sprite/shift/deflation/pop updates match CPU0");
    memcpy(memory,cpu1rom,8192);
    for(unsigned scenario=0;scenario<20000;scenario++){
        memset(memory+0x8000,0,0x2000);ArcadeInitStage(1);ArcadeEnemiesInit();ArcadeRocksInit();ArcadeCombatInit();
        unsigned dir=((random32()>>16)&3)*2,request=scenario%5==0?8:((random32()>>16)&3)*2;
        unsigned buttons=((random32()>>16)&3)<<4;
        arcade_game_state[G_X]=17+2*((random32()>>16)%105);arcade_game_state[G_Y]=8+2*((random32()>>16)%117);
        arcade_game_state[G_DIR]=arcade_game_state[G_PREVIOUS]=dir;arcade_game_state[G_CLOCK]=random32()>>16;
        arcade_game_state[G_CRUSHING]=(dir<<5)|(scenario%3==0?H_TETHER:0)|(scenario%2?H_AUTO:0);
        arcade_game_state[H_CANCEL]=(random32()>>16)%32;arcade_game_state[H_COUNTER]=random32()>>16;
        arcade_game_state[H_TIMER]=30;arcade_game_state[G_DIFFICULTY]|=8;
        if(scenario%7==0)arcade_game_state[G_FLAGS]|=8;
        if(!(arcade_game_state[G_FLAGS]&8) && !(arcade_game_state[G_CRUSHING]&H_TETHER))arcade_game_state[G_DIFFICULTY]&=~8;
        sync_combat(buttons);memory[0x85b0]=request|buttons;memory[0x85b3]=arcade_game_state[G_CLOCK];memory[0x85b2]=0;
        for(unsigned slot=0;slot<8;slot++){memory[0x8465+slot*8]=ArcadeRockX(slot);memory[0x8466+slot*8]=ArcadeRockY(slot);}
        z80ex_set_reg(cpu,regPC,0x01c0);z80ex_set_reg(cpu,regSP,0x8b7e);
        unsigned instructions=0;while(z80ex_get_reg(cpu,regPC)!=0x029d){assert(instructions++<2000);z80ex_step(cpu);}calls++;
        ArcadeCombatPlayer(request,!(buttons&32));
        assert(memory[0x98a2]==arcade_game_state[G_X] && memory[0x98a3]==arcade_game_state[G_Y]);
        assert((memory[0x85ae]&~48)==arcade_game_state[G_DIR] && (memory[0x85af]&~48)==arcade_game_state[G_PREVIOUS]);
        assert(memory[0x85b3]==arcade_game_state[G_CLOCK] && memory[0x85b2]==arcade_game_state[G_ANIM]);
        assert(memory[0x879f]==arcade_game_state[H_CANCEL]);compare(60000+scenario,1);
    }
    puts("  20000 CPU1 movement/shot freeze/tether cancellation fragments match");
    memcpy(memory,cpu0rom,16384);
    for(unsigned scenario=0;scenario<10000;scenario++){
        memset(memory+0x8000,0,0x2000);ArcadeInitStage(1+scenario%255);ArcadeEnemiesInit();ArcadeCombatInit();
        unsigned initial=(random32()>>8)%100000;
        ArcadeAddScore(initial/2);ArcadeAddScore(initial-initial/2);
        unsigned slot=(scenario&1)?4:0;uint8_t*e=arcade_enemies+slot*E_SIZE;
        e[E_STATE]=16|(slot?1:0);e[E_FLAGS2]=0;e[E_Y]=random32()>>16;
        arcade_game_state[G_ROCK_KILLS]=(slot+1)<<4;arcade_game_state[G_DIR]=((random32()>>16)&3)*2;
        sync_combat(16);call(0x0e9f);ArcadePumpAdvance();compare(80000+scenario,1);
    }
    puts("  10000 pop scores, depth/horizontal Fygar bonuses, speed steps and six-digit wrap cases match");
    FILE*vectors=fopen(argv[2],"w");assert(vectors);fputs("[",vectors);
    const unsigned lengths[]={144,144,144,144,240,144,128,128};
    for(unsigned which=0;which<8;which++){
        memset(memory+0x8000,0,0x2000);ArcadeInitStage(1);ArcadeEnemiesInit();ArcadeRocksInit();ArcadeCombatInit();
        for(unsigned n=0;n<1008;n++)ArcadeWriteTile(visible[n],12);
        unsigned direction=which<4?which*2:2;
        arcade_game_state[G_DIR]=arcade_game_state[G_PREVIOUS]=direction;
        unsigned qa=0x83a0-((uint8_t)(113+(direction!=0 && direction!=6?6:0)-17)>>3)*32+((128+(direction!=0 && direction!=6?6:0))>>3);
        arcade_game_state[G_QUAD_LO]=qa;arcade_game_state[G_QUAD_HI]=qa>>8;
        for(unsigned n=0;n<8;n++){arcade_enemies[n*E_SIZE+E_X]=arcade_enemies[n*E_SIZE+E_Y]=0;arcade_enemies[n*E_SIZE+E_CONTROL]=128;}
        for(unsigned n=1;n<7;n++)ArcadeRockSet(n,96,255,0,0,0x1e);
        for(unsigned n=0;n<6;n++)arcade_game_state[G_ENEMY_SPEEDS+n]=0;
        arcade_game_state[G_ENEMY_SPEED]=0;
        if(which!=7){
            unsigned slot=which==3?4:0;uint8_t*e=arcade_enemies+slot*E_SIZE;e[E_CONTROL]=0;
            e[E_X]=113+(direction==2?32:direction==6?-32:0);e[E_Y]=128+(direction==4?32:direction==0?-32:0);e[E_DIR]=(direction+4)&7;
        }else{
            for(unsigned n=0;n<4;n++)ArcadeWriteTile(n<2?0x8210u+n:0x81eeu+n,6);
        }
        sync_combat(48);memory[0x840d]=1;memory[0x8646]=0;memory[0x87f0]=0;
        memory[0x85b3]=0;memory[0x85b2]=0;word(0x85d6,qa);word(0x85d8,qa-32);word(0x85da,qa+1);word(0x85dc,qa-31);
        for(unsigned slot=0;slot<8;slot++){
            memory[0x864b+slot]=arcade_game_state[G_ENEMY_TURNS+slot];memory[0x8467+slot*8]=255;
            memory[0x8465+slot*8]=0;memory[0x8466+slot*8]=96;
        }
        memset(memory+0x87a0,0,6);memory[0x87bd]=0;
        fprintf(vectors,"%s{\"case\":%u,\"state\":",which?",":"",which);json_bytes(vectors,arcade_game_state,54);
        fputs(",\"enemies\":",vectors);json_bytes(vectors,arcade_enemies,88);fputs(",\"inflate\":",vectors);json_bytes(vectors,arcade_inflate,8);
        fputs(",\"rocks\":",vectors);json_bytes(vectors,arcade_rocks,18);fputs(",\"vram\":",vectors);json_bytes(vectors,vram,1008);fputs(",\"fields\":[",vectors);
        unsigned previous=0,phase=0,popped=0;
        for(unsigned field=0;field<lengths[which];field++){
            unsigned held=which==4?field<13:which==5?(field%4<2):which==6?(field<20 || field>=80):which==7?!(field==24||field==25||field==52||field==53):1;
            unsigned buttons=(held?0:32)|((held&&!previous)?0:16);previous=held;
            unsigned request=which==6 && field>=20 && field<40?4:8;
            unsigned pad=(held?1:0)|(request==4?32:0);
            fprintf(vectors,"%s{\"pad\":%u,\"patches\":[",field?",":"",pad);
            if(which==7 && (field==24 || field==52)){
                unsigned count=field==24?1:4;
                for(unsigned n=0;n<count;n++){
                    unsigned address=n<2?0x8210u+n:0x81eeu+n,code=field==24?127:12;
                    memory[address]=code;ArcadeWriteTile(address,code);unsigned cell=ArcadeScreenCell(address);
                    fprintf(vectors,"%s[%u,%u]",n?",":"",cell,vram[cell]);
                }
            }
            fputs("],\"state\":",vectors);
            unsigned ticks=ArcadeGameTicks();
            while(ticks--){
                memory[0x9a8f]=memory[0x9a90]=memory[0x9a8b]=0;arcade_game_state[G_SOUND_EVENTS]=arcade_game_state[G_DUG]=memory[0x8656]=0;
                memcpy(memory,cpu1rom,8192);memory[0x85b0]=request|buttons;
                z80ex_set_reg(cpu,regPC,0x01c0);z80ex_set_reg(cpu,regSP,0x8b7e);
                unsigned instructions=0;while(z80ex_get_reg(cpu,regPC)!=0x029d){assert(instructions++<2000);z80ex_step(cpu);}calls++;
                call(0x130e);ArcadeCombatPlayer(request,!(buttons&32));ArcadePlayerTerrain();
                memcpy(memory,cpu0rom,16384);word(0x8423,phase++);call(0x1f00);ArcadeRocksFrame();ArcadeEnemiesFrame();
                unsigned step=memory[0x8410];call(0x0da2);ArcadeHarpoonFrame(buttons);
                if(memory[0x8410]!=step){
                    memcpy(memory,cpu1rom,8192);memory[0x898d]=0;call(0x1b9f);memcpy(memory,cpu0rom,16384);
                }
                compare(100000+which*256+field,1);
                assert((memory[0x85ae]&~48)==arcade_game_state[G_DIR] && (memory[0x85af]&~48)==arcade_game_state[G_PREVIOUS]);
                assert(memory[0x98a2]==arcade_game_state[G_X] && memory[0x98a3]==arcade_game_state[G_Y]);
                assert(memory[0x85b3]==arcade_game_state[G_CLOCK] && memory[0x85b2]==arcade_game_state[G_ANIM]);
                if(arcade_game_state[G_DUG]&4)ArcadeAddScore(1);
                if(arcade_enemies[(which==3?4:0)*E_SIZE+E_STATE]&32)popped=1;
                buttons|=16;
            }
            json_bytes(vectors,arcade_game_state,54);fputs(",\"enemies\":",vectors);json_bytes(vectors,arcade_enemies,88);
            fputs(",\"inflate\":",vectors);json_bytes(vectors,arcade_inflate,8);fputs("}",vectors);
        }
        if(which<4 || which==5)assert(popped);
        fprintf(vectors,"],\"popped\":%u}",popped);
    }
    fputs("]\n",vectors);fclose(vectors);
    puts("  1216 original-ROM integration fields saved: four directions, auto/rapid pump, deflate, cancel and dirt/relaunch");
    z80ex_destroy(cpu);printf("Arcade combat core: PASS (%u original Z80 routine calls)\n",calls);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'combat_oracle.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable',
                    '-fsanitize=undefined','-DDD_GAME_HOST','-DDD_GAME_COMBAT','-DDD_GAME_ROCKS','-I'+str(arcade),'-I'+str(prefix/'include'),str(path),
                    *[str(arcade/name) for name in ('game_core.c','enemy_core.c','rock_core.c','combat_core.c')],
                    '-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/combat-vectors.json')],check=True)
