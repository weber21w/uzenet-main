#!/usr/bin/env python3
"""Compare the compact enemy core with actual Namco rev-2 Z80 routines."""
from pathlib import Path
import subprocess,tempfile,runpy,argparse
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
parser=argparse.ArgumentParser();parser.add_argument('--vectors',type=Path,default=arcade/'generated/enemy-vectors.json');args=parser.parse_args()
base=runpy.run_path(str(arcade/'tools/test_game_core.py'))['c'].split('int main(')[0]
c=base+r'''
static const unsigned offsets[]={0,1,3,4,5,8,9,11,6,14,15};
static void sync_globals(void){
    word(0x85f4,arcade_game_state[G_RANDOM_LO]|(arcade_game_state[G_RANDOM_HI]<<8));
    memory[0x98a2]=arcade_game_state[G_X];memory[0x98a3]=arcade_game_state[G_Y];
    memory[0x8646]=arcade_game_state[G_STATUS];memory[0x8653]=arcade_game_state[G_ENEMY_TURBO];
    memory[0x87f0]=arcade_game_state[G_ESCAPE];memory[0x87bd]=arcade_game_state[G_ENEMY_SPEED];
    memory[0x840f]=arcade_game_state[G_ROUND]>15?15:arcade_game_state[G_ROUND];
    memory[0x8657]=0;
    for(unsigned n=0;n<6;n++)memory[0x87a0+n]=arcade_game_state[G_ENEMY_SPEEDS+n];
}
static void compare_enemy(unsigned scenario,unsigned slot){
    unsigned a=0x8525+slot*16;
    for(unsigned n=0;n<E_SIZE;n++){
        if(memory[a+offsets[n]]!=ArcadeEnemyNative(arcade_enemies+slot*E_SIZE,n)){
            fprintf(stderr,"enemy scenario %u slot %u byte %u (native +%u): Z80 %02x C %02x\n",scenario,slot,n,offsets[n],memory[a+offsets[n]],arcade_enemies[slot*E_SIZE+n]);exit(1);
        }
    }
    assert(memory[0x864b+slot]==arcade_game_state[G_ENEMY_TURNS+slot]);
    assert(memory[a+10]==arcade_game_state[G_ENEMY_ANIM+slot]);
    assert(memory[0x85f4]==arcade_game_state[G_RANDOM_LO] && memory[0x85f5]==arcade_game_state[G_RANDOM_HI]);
}
int main(int argc,char**argv){
    assert(argc==3);char file[16];for(unsigned n=0;n<4;n++){snprintf(file,sizeof file,"dd1a.%u",n+1);load(argv[1],file,cpu0rom+n*4096,4096);}
    load(argv[1],"dd1a.5",cpu1rom,4096);load(argv[1],"dd1a.6",cpu1rom+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);
    memcpy(memory,cpu1rom,8192);
    for(unsigned round=1;round<256;round++)for(unsigned diff=0;diff<4;diff++){
        arcade_game_state[G_ROUND]=round;ArcadeEnemyDifficulty(diff);
        memory[0x8657]=memory[0x8400]=0;memory[0x898d]=diff;memory[0x8410]=round>15?15:round;memory[0x840d]=round;
        call(0x1b9f);
        assert(memory[0x87bd]==arcade_game_state[G_ENEMY_SPEED]);
        for(unsigned n=0;n<6;n++)assert(memory[0x87a0+n]==arcade_game_state[G_ENEMY_SPEEDS+n]);
    }
    printf("  1020 round/difficulty combinations match original CPU1 speed tables\n");
    memcpy(memory,cpu0rom,16384);ArcadeInitStage(1);
    for(unsigned kind=0;kind<4;kind++)for(unsigned flags=0;flags<2;flags++)for(unsigned anim=0;anim<256;anim++){
        memset(memory+0x8525,0,16);memset(arcade_enemies,0,sizeof arcade_enemies);
        arcade_game_state[G_FLAGS]=memory[0x8401]=flags?128:0;
        arcade_game_state[G_ENEMY_SPEED]=0;for(unsigned n=0;n<6;n++)arcade_game_state[G_ENEMY_SPEEDS+n]=0;
        arcade_game_state[G_ENEMY_ANIM]=memory[0x852f]=anim;
        arcade_game_state[G_ENEMY_TURNS]=memory[0x864b]=0;
        arcade_game_state[G_RANDOM_LO]=arcade_game_state[G_RANDOM_HI]=0;
        arcade_enemies[E_STATE]=kind;arcade_enemies[E_X]=113;arcade_enemies[E_Y]=128;
        for(unsigned n=0;n<E_SIZE;n++)memory[0x8525+offsets[n]]=ArcadeEnemyNative(arcade_enemies,n);
        sync_globals();z80ex_set_reg(cpu,regHL,0x8525);call(0x2339);ArcadeEnemyUpdate(0);compare_enemy(60000+anim,0);
    }
    printf("  2048 walking/ghost animation and freeze states match CPU0\n");
    for(unsigned mask=0;mask<16;mask++){
        ArcadeInitStage(1);memset(memory+0x8000,0,0x2000);
        for(unsigned n=0;n<1008;n++)memory[visible[n]]=ArcadeReadTile(visible[n]);
        memset(arcade_enemies,0,sizeof arcade_enemies);memset(memory+0x8525,0,16);
        uint8_t *e=arcade_enemies;e[E_STATE]=2;e[E_X]=113;e[E_Y]=128;
        arcade_game_state[G_X]=113;arcade_game_state[G_Y]=128;
        arcade_game_state[G_ENEMY_SPEED]=255;
        const unsigned corners[]={0x8230,0x8210,0x8231,0x8211};
        for(unsigned n=0;n<4;n++){
            uint8_t tile=(mask&(1u<<n))?12:127;
            memory[corners[n]]=tile;ArcadeWriteTile(corners[n],tile);
        }
        for(unsigned n=0;n<E_SIZE;n++)memory[0x8525+offsets[n]]=ArcadeEnemyNative(e,n);
        sync_globals();z80ex_set_reg(cpu,regHL,0x8525);call(0x2339);ArcadeEnemyUpdate(0);compare_enemy(90000+mask,0);
        assert((e[E_STATE]&2u)==(mask==15u?0u:2u));
    }
    puts("  All 16 ghost tunnel-corner combinations match original CPU0 snap/retry behavior");
    for(unsigned scenario=0;scenario<60000;scenario++){
        unsigned slot=scenario&7,a=0x8525+slot*16;memset(memory+a,0,16);
        for(unsigned n=0;n<E_SIZE;n++)arcade_enemies[slot*E_SIZE+n]=0;
        uint8_t*e=arcade_enemies+slot*E_SIZE;
        e[E_STATE]=(scenario&1)|((scenario%3)==0?2:0);
        e[E_FLAGS]=random32()&0x43;e[E_CONTROL]=random32()&0xc0;
        e[E_X]=(random32()%105)*2+17;e[E_Y]=(random32()%117)*2+8;
        if(scenario&4){e[E_X]=(random32()%14)*16+17;e[E_Y]=(random32()%14)*16+32;}
        e[E_CLOCK]=random32();e[E_TIMER]=random32()%41;e[E_DIR]=(random32()&3)*2;
        e[E_TARGET_Y]=random32();e[E_SPRITE]=(e[E_STATE]&1)?0x24:0x20;
        ArcadeEnemySetRange(e,random32()%3);
        arcade_game_state[G_ENEMY_ANIM+slot]=random32();memory[a+10]=arcade_game_state[G_ENEMY_ANIM+slot];
        arcade_game_state[G_ROUND]=(scenario%255)+1;ArcadeEnemyDifficulty(scenario&3);
        arcade_game_state[G_RANDOM_LO]=random32();arcade_game_state[G_RANDOM_HI]=random32();
        arcade_game_state[G_X]=(random32()%105)*2+17;arcade_game_state[G_Y]=(random32()%117)*2+8;
        arcade_game_state[G_STATUS]=random32()&8;arcade_game_state[G_ENEMY_TURBO]=random32()&2;
        arcade_game_state[G_ESCAPE]=scenario%7==0;
        arcade_game_state[G_FLAGS]=scenario%11==0?128:0;memory[0x8401]=arcade_game_state[G_FLAGS];
        arcade_game_state[G_ENEMY_TURNS+slot]=random32();memory[0x864b+slot]=arcade_game_state[G_ENEMY_TURNS+slot];
        for(unsigned n=0;n<1008;n++){
            unsigned code=(scenario%4==0)?codes[random32()%20]:12;
            if(scenario%4==1)code=127;
            memory[visible[n]]=code;ArcadeWriteTile(visible[n],code);
        }
        for(unsigned n=0;n<E_SIZE;n++)memory[a+offsets[n]]=ArcadeEnemyNative(e,n);
        sync_globals();
        z80ex_set_reg(cpu,regHL,a);call(0x2339);ArcadeEnemyUpdate(slot);
        compare_enemy(scenario,slot);
    }
    printf("  60000 normal/ghost/fire movement calls match original CPU0 actor state and PRNG\n");
    FILE*vectors=fopen(argv[2],"w");assert(vectors);fputs("[",vectors);
    const unsigned rounds[]={1,4,16,31,255};
    for(unsigned which=0;which<5;which++){
        memset(memory+0x8000,0,0x2000);ArcadeInitStage(rounds[which]);ArcadeEnemiesInit();
        for(unsigned n=0;n<1008;n++)memory[visible[n]]=ArcadeReadTile(visible[n]);
        for(unsigned slot=0;slot<8;slot++){
            for(unsigned n=0;n<E_SIZE;n++)memory[0x8525+slot*16+offsets[n]]=ArcadeEnemyNative(arcade_enemies+slot*E_SIZE,n);
            memory[0x864b+slot]=arcade_game_state[G_ENEMY_TURNS+slot];
        }
        sync_globals();memory[0x8401]=16;
        fprintf(vectors,"%s{\"round\":%u,\"initial_state\":[",which?",":"",rounds[which]);
        for(unsigned n=0;n<54;n++)fprintf(vectors,"%s%u",n?",":"",arcade_game_state[n]);
        fputs("],\"initial_enemies\":[",vectors);
        for(unsigned n=0;n<sizeof arcade_enemies;n++)fprintf(vectors,"%s%u",n?",":"",arcade_enemies[n]);
        fputs("],\"fields\":[",vectors);
        unsigned tick=0;
        for(unsigned field=0;field<128;field++){
            unsigned ticks=ArcadeGameTicks();
            while(ticks--){
                unsigned start=(tick++&1)?4:0;
                for(unsigned slot=start;slot<start+4;slot++){z80ex_set_reg(cpu,regHL,0x8525+slot*16);call(0x2339);}
                ArcadeEnemiesFrame();
                for(unsigned slot=0;slot<8;slot++)compare_enemy(120000+field,slot);
            }
            fprintf(vectors,"%s{\"enemies\":[",field?",":"");
            for(unsigned n=0;n<sizeof arcade_enemies;n++)fprintf(vectors,"%s%u",n?",":"",arcade_enemies[n]);
            fputs("],\"globals\":[",vectors);
            for(unsigned n=G_RANDOM_LO;n<54;n++)fprintf(vectors,"%s%u",n==G_RANDOM_LO?"":",",arcade_game_state[n]);
            fputs("]}",vectors);
        }
        fputs("]}",vectors);
    }
    fputs("]\n",vectors);fclose(vectors);
    printf("  640 original-ROM enemy field vectors saved across five rounds\n");
    z80ex_destroy(cpu);printf("Arcade enemy core: PASS (%u original Z80 routine calls)\n",calls);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'enemy_oracle.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable',
                    '-fsanitize=undefined','-DDD_GAME_HOST','-I'+str(arcade),'-I'+str(prefix/'include'),str(path),
                    str(arcade/'game_core.c'),str(arcade/'enemy_core.c'),'-L'+str(prefix/'lib/x86_64-linux-gnu'),
                    '-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(args.vectors)],check=True)
