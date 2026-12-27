#!/usr/bin/env python3
"""Execute original CPU0 rock routines against the compact rock state machine."""
from pathlib import Path
import subprocess,tempfile,runpy
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
base=runpy.run_path(str(arcade/'tools/test_game_core.py'))['c'].split('int main(')[0]
c=base+r'''
static const unsigned enemy_offsets[]={0,1,3,4,5,8,9,11,6,14,15};
static void json_bytes(FILE*f,const uint8_t*bytes,unsigned count){
    fputs("[",f);for(unsigned n=0;n<count;n++)fprintf(f,"%s%u",n?",":"",bytes[n]);fputs("]",f);
}
static void clear_sounds(void){memory[0x9a8a]=memory[0x9a8c]=memory[0x9a8d]=0;arcade_game_state[17]=0;}
static void compare_rock(unsigned scenario,unsigned slot){
    unsigned a=0x8465+slot*8;
    unsigned actual[]={ArcadeRockX(slot),ArcadeRockY(slot),ArcadeRockFlags(slot),ArcadeRockHit(slot),ArcadeRockTimer(slot)};
    for(unsigned n=0;n<5;n++)if(actual[n]!=memory[a+n]){
        fprintf(stderr,"rock case %u slot %u byte %u Z80=%02x C=%02x\n",scenario,slot,n,memory[a+n],actual[n]);exit(1);
    }
    if(ArcadeRockSprite(slot)!=memory[0x983c+slot*2]){
        fprintf(stderr,"rock sprite case %u Z80=%02x C=%02x\n",scenario,memory[0x983c+slot*2],ArcadeRockSprite(slot));exit(1);
    }
    assert(memory[0x8646]==arcade_game_state[G_STATUS]);assert(memory[0x98a3]==arcade_game_state[G_Y]);
    assert(memory[0x87c5]==(arcade_game_state[G_CRUSHING]&1));if(memory[0x8646]&1)assert(memory[0x8647]==arcade_game_state[G_CRUSH_DELAY]);
    assert(memory[0x87f0]==arcade_game_state[G_ESCAPE]);
    unsigned sound=(memory[0x9a8a]?ROCK_SOUND_CRUSH:0)|(memory[0x9a8c]?ROCK_SOUND_IMPACT:0)|(memory[0x9a8d]?ROCK_SOUND_FALL:0);
    assert(sound==arcade_game_state[17]);
    for(unsigned slot=0;slot<8;slot++)for(unsigned n=0;n<E_SIZE;n++){
        if(memory[0x8525+slot*16+enemy_offsets[n]]!=ArcadeEnemyNative(arcade_enemies+slot*E_SIZE,n)){
            fprintf(stderr,"rock/enemy case %u slot %u byte %u Z80=%02x C=%02x\n",scenario,slot,n,memory[0x8525+slot*16+enemy_offsets[n]],arcade_enemies[slot*E_SIZE+n]);exit(1);
        }
    }
    for(unsigned n=0;n<1008;n++)if(visible[n]>=0x8040 && visible[n]<0x83c0){
        if(memory[visible[n]]!=ArcadeReadTile(visible[n])){
            fprintf(stderr,"rock terrain case %u address %04x Z80=%02x C=%02x\n",scenario,visible[n],memory[visible[n]],ArcadeReadTile(visible[n]));exit(1);
        }
    }
}
int main(int argc,char**argv){
    assert(argc==3);char file[16];for(unsigned n=0;n<4;n++){snprintf(file,sizeof file,"dd1a.%u",n+1);load(argv[1],file,cpu0rom+n*4096,4096);}
    load(argv[1],"dd1a.5",cpu1rom,4096);load(argv[1],"dd1a.6",cpu1rom+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);memcpy(memory,cpu0rom,16384);
    for(unsigned round=1;round<256;round++){
        memset(memory+0x8000,0,0x2000);ArcadeInitStage(round);ArcadeRocksInit();
        memory[0x8627]=round;call(0x1ac6);
        for(unsigned slot=0;slot<8;slot++){
            unsigned a=0x8465+slot*8;
            assert(ArcadeRockX(slot)==memory[a] && ArcadeRockY(slot)==memory[a+1] && ArcadeRockFlags(slot)==memory[a+2]);
        }
    }
    puts("  all 255 round rock tables match native CPU0, including unused slots");
    const uint8_t states[]={0,3,7,0x8d,0x8f,0x11,0xff};
    const uint8_t sprites[]={0x1e,0x1f,0x74,0x75,0x32};
    for(unsigned scenario=0;scenario<20000;scenario++){
        memset(memory+0x8400,0,0x1c00);ArcadeInitStage(1+scenario%255);ArcadeEnemiesInit();ArcadeRocksInit();
        for(unsigned n=0;n<1008;n++){
            unsigned code=scenario%3==0?12:scenario%3==1?127:codes[random32()%20];
            memory[visible[n]]=code;ArcadeWriteTile(visible[n],code);
        }
        unsigned slot=1+scenario%6,a=0x8465+slot*8;
        unsigned state=states[random32()%7],y=8*(1+random32()%30),timer=random32()%21,sprite=sprites[random32()%5],hit=(random32()>>16)&1?255:0;
        if(state==0xff || state==0x11){y=state==0xff?96:144;hit=timer=0;}
        ArcadeRockSet(slot,y,state,hit,timer,sprite);
        memory[a]=ArcadeRockX(slot);memory[a+1]=y;memory[a+2]=state;memory[a+3]=hit;memory[a+4]=timer;
        memory[0x983c+slot*2]=sprite;
        arcade_game_state[G_X]=memory[0x98a2]=(random32()>>16)%224+1;
        arcade_game_state[G_Y]=memory[0x98a3]=(random32()>>16)%256;
        arcade_game_state[G_STATUS]=memory[0x8646]=(random32()>>16)&3;
        arcade_game_state[G_CRUSHING]=memory[0x87c5]=(random32()>>16)&1;
        arcade_game_state[G_CRUSH_DELAY]=memory[0x8647]=(random32()>>16);
        arcade_game_state[G_ESCAPE]=memory[0x87f0]=(random32()>>16)&3;
        arcade_game_state[17]=0;
        for(unsigned n=0;n<8;n++){
            uint8_t *e=arcade_enemies+n*E_SIZE;
            e[E_STATE]=((random32()>>16)&0xbf);e[E_X]=(random32()>>16);e[E_Y]=(random32()>>16);
            e[E_FLAGS]=(random32()>>16)&64;
            e[E_SPRITE]=(random32()>>16)&1?0x20:0x80;e[E_DIR]=(random32()>>16);
            for(unsigned k=0;k<E_SIZE;k++)memory[0x8525+n*16+enemy_offsets[k]]=ArcadeEnemyNative(e,k);
        }
        z80ex_set_reg(cpu,regHL,a);call(0x1f75);ArcadeRockStep(slot);compare_rock(scenario,slot);
        for(unsigned n=0;n<8;n++)if(arcade_enemies[n*E_SIZE+E_STATE]&128u)assert(ArcadeEnemyFireLength(n)==0);
    }
    puts("  20000 support/wobble/fall/crush/shatter calls match CPU0 state, terrain, actors and sound events");
    /* Dynamic player blocking must follow the current rock position, rather
     * than retaining the original round-table position after it falls. */
    memcpy(memory,cpu1rom,8192);
    for(unsigned slot=1;slot<7;slot++)for(unsigned row=1;row<31;row++)for(unsigned dir=0;dir<8;dir+=2)for(unsigned mode=0;mode<3;mode++){
        ArcadeInitStage(4);ArcadeRocksInit();unsigned ry=row*8;
        unsigned flag=mode==0?0:mode==1?0x8d:0x11;
        ArcadeRockSet(slot,ry,flag,0,10,0x1e);
        for(unsigned n=0;n<8;n++){memory[0x8465+n*8]=ArcadeRockX(n);memory[0x8466+n*8]=ArcadeRockY(n);}
        unsigned raw=ArcadeSpawn(1,slot),rx=raw?((raw<<4)+1)&255:113;
        arcade_game_state[G_X]=memory[0x98a2]=(rx+(dir==2?-16:dir==6?16:0))&255;
        arcade_game_state[G_Y]=memory[0x98a3]=(ry+(dir==0?16:dir==4?-16:0))&255;
        arcade_game_state[G_DIR]=memory[0x85ae]=dir;arcade_game_state[G_PREVIOUS]=memory[0x85af]=dir;
        arcade_game_state[G_CLOCK]=memory[0x85b3]=0;arcade_game_state[G_FLAGS]=memory[0x8401]=16;
        arcade_game_state[G_ANIM]=memory[0x85b2]=0;memory[0x85b0]=dir;memory[0x8657]=0;
        call(0x10c7);ArcadePlayerFrame(dir);
        unsigned addresses[]={0x98a2,0x98a3,0x85ae,0x85af,0x85b3,0x8401,0x85b2};
        for(unsigned n=0;n<7;n++)assert(memory[addresses[n]]==arcade_game_state[n]);
    }
    puts("  2160 player movement calls follow moved, shattering and removed rocks exactly");
    FILE*vectors=fopen(argv[2],"w");assert(vectors);fputs("[",vectors);
    for(unsigned which=0;which<5;which++){
        memcpy(memory,cpu0rom,16384);memset(memory+0x8000,0,0x2000);
        ArcadeInitStage(1);ArcadeEnemiesInit();ArcadeRocksInit();
        for(unsigned n=0;n<6;n++){arcade_game_state[G_ENEMY_SPEEDS+n]=0;}
        arcade_game_state[G_ENEMY_SPEED]=0;
        for(unsigned slot=1;slot<7;slot++)ArcadeRockSet(slot,96,255,0,0,0x1e);
        ArcadeRockSet(1,64,0,0,0,0x1e);
        for(unsigned n=0;n<8;n++){
            uint8_t*e=arcade_enemies+n*E_SIZE;e[E_X]=e[E_Y]=0;e[E_CONTROL]=128;
            if(which==3 && (n==0 || n==4)){e[E_CONTROL]=0;e[E_X]=n==0?81:89;e[E_Y]=80;}
        }
        if(which==2){arcade_game_state[G_X]=81;arcade_game_state[G_Y]=80;}
        unsigned px=arcade_game_state[G_X],py=arcade_game_state[G_Y];
        unsigned qa=0x83a0-((uint8_t)(px+6-17)>>3)*32+((uint8_t)(py+6)>>3);
        arcade_game_state[G_QUAD_LO]=qa;arcade_game_state[G_QUAD_HI]=qa>>8;
        for(unsigned n=0;n<8;n++){ArcadeWriteTile(0x82a8+n,127);ArcadeWriteTile(0x8288+n,127);}
        for(unsigned n=2;n<8;n++){ArcadeWriteTile(0x82a8+n,12);ArcadeWriteTile(0x8288+n,12);}
        ArcadeWriteTile(0x82aa,127);ArcadeWriteTile(0x828a,127);
        for(unsigned n=0;n<1008;n++)memory[visible[n]]=ArcadeReadTile(visible[n]);
        for(unsigned slot=0;slot<8;slot++){
            unsigned a=0x8465+slot*8;memory[a]=ArcadeRockX(slot);memory[a+1]=ArcadeRockY(slot);memory[a+2]=ArcadeRockFlags(slot);
            memory[0x983c+slot*2]=ArcadeRockSprite(slot);
            for(unsigned n=0;n<E_SIZE;n++)memory[0x8525+slot*16+enemy_offsets[n]]=ArcadeEnemyNative(arcade_enemies+slot*E_SIZE,n);
            memory[0x864b+slot]=arcade_game_state[G_ENEMY_TURNS+slot];
        }
        const unsigned player_addresses[]={0x98a2,0x98a3,0x85ae,0x85af,0x85b3,0x8401,0x85b2,0x840d,0x8656};
        for(unsigned n=0;n<9;n++)memory[player_addresses[n]]=arcade_game_state[n];
        word(0x85d6,qa);word(0x85d8,qa-32);word(0x85da,qa+1);word(0x85dc,qa-31);
        memory[0x840f]=1;memory[0x8410]=1;memory[0x840d]=1;
        fprintf(vectors,"%s{\"case\":%u,\"state\":",which?",":"",which);json_bytes(vectors,arcade_game_state,54);
        fputs(",\"enemies\":",vectors);json_bytes(vectors,arcade_enemies,88);
        fputs(",\"rocks\":",vectors);json_bytes(vectors,arcade_rocks,18);
        fputs(",\"vram\":",vectors);json_bytes(vectors,vram,1008);
        fputs(",\"fields\":[",vectors);
        unsigned phase=0;
        for(unsigned field=0;field<256;field++){
            unsigned patch=field==16 || (which==1 && field==32) || (which==4 && field==64);
            fputs(field?",{\"patches\":[":"{\"patches\":[",vectors);
            if(patch){
                unsigned code=(which==1 && field==32)?127:12;
                for(unsigned n=0;n<2;n++){
                    if(which==4 && ((field==16 && n==1)||(field==64 && n==0)))continue;
                    unsigned address=n==0?0x82aa:0x828a;memory[address]=code;ArcadeWriteTile(address,code);
                    unsigned cell=ArcadeScreenCell(address);fprintf(vectors,"%s[%u,%u]",n && which!=4?",":"",cell,vram[cell]);
                }
            }
            fputs("],\"state\":",vectors);
            unsigned ticks=ArcadeGameTicks();
            while(ticks--){
                clear_sounds();arcade_game_state[G_DUG]=memory[0x8656]=0;
                memcpy(memory,cpu0rom,16384);z80ex_set_reg(cpu,regPC,0x062f);
                unsigned instructions=0;while(z80ex_get_reg(cpu,regPC)!=0x0654){assert(instructions++<100);z80ex_step(cpu);}calls++;
                if(arcade_game_state[G_STATUS]&2){if(arcade_game_state[G_CRUSH_DELAY])arcade_game_state[G_CRUSH_DELAY]--;else arcade_game_state[G_FLAGS]|=128;}
                if(!(memory[0x8646]&1) && !(memory[0x8401]&128)){
                    memcpy(memory,cpu1rom,8192);memory[0x85b0]=8;call(0x10c7);call(0x130e);
                    ArcadePlayerFrame(8);ArcadePlayerTerrain();memcpy(memory,cpu0rom,16384);
                }
                word(0x8423,phase++);
                if(!(memory[0x8401]&128) || (memory[0x87f0]&2)){call(0x1f00);ArcadeRocksFrame();ArcadeEnemiesFrame();}
                else arcade_game_state[G_ENEMY_PHASE]++;
                for(unsigned n=0;n<9;n++)if(memory[player_addresses[n]]!=arcade_game_state[n]){
                    fprintf(stderr,"fixture %u field %u player byte %u Z80=%02x C=%02x\n",which,field,n,memory[player_addresses[n]],arcade_game_state[n]);exit(1);
                }
                for(unsigned slot=1;slot<7;slot++)compare_rock(30000+which*256+field,slot);
                for(unsigned slot=0;slot<8;slot++)assert(memory[0x852f+slot*16]==arcade_game_state[G_ENEMY_ANIM+slot]);
                assert(arcade_game_state[G_ENEMY_PHASE]==(phase&255));
                if(arcade_game_state[G_DUG]&4){if(!++arcade_game_state[G_SCORE_LO])arcade_game_state[G_SCORE_HI]++;}
                if(!++arcade_game_state[20])arcade_game_state[21]++;
            }
            json_bytes(vectors,arcade_game_state,54);fputs(",\"enemies\":",vectors);json_bytes(vectors,arcade_enemies,88);
            fputs(",\"rocks\":",vectors);json_bytes(vectors,arcade_rocks,18);fputs("}",vectors);
        }
        fputs("]}",vectors);
    }
    fputs("]\n",vectors);fclose(vectors);
    puts("  1280 original-ROM integration field vectors saved: support loss, early landing, player/enemy crush and partial support");
    z80ex_destroy(cpu);printf("Arcade rock core: PASS (%u original Z80 routine calls)\n",calls);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'rock_oracle.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable',
                    '-fsanitize=undefined','-DDD_GAME_HOST','-DDD_GAME_ROCKS','-DDD_GAME_COMBAT','-I'+str(arcade),'-I'+str(prefix/'include'),str(path),
                    str(arcade/'game_core.c'),str(arcade/'enemy_core.c'),str(arcade/'rock_core.c'),str(arcade/'combat_core.c'),'-L'+str(prefix/'lib/x86_64-linux-gnu'),
                    '-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/rock-vectors.json')],check=True)
