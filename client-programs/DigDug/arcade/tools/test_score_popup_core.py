#!/usr/bin/env python3
"""Compare shared monster/fruit score-popup gates with actual rev-2 Z80 code."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
ARCADE = ROOT / 'arcade'
PREFIX = ARCADE / 'default/test_tools/unpack/usr'
C = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <z80ex/z80ex.h>
#include "game_core.h"
uint8_t vram[1009],arcade_game_state[54];
static uint8_t memory[65536],cpu0[16384],cpu1[8192];
static Z80EX_CONTEXT *cpu;
void ArcadeLifeSound(uint8_t id){(void)id;}
static uint8_t rd(Z80EX_CONTEXT*c,uint16_t a,int m,void*u){(void)c;(void)m;(void)u;return memory[a];}
static void wr(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)u;if(a>=0x4000)memory[a]=v;}
static uint8_t pr(Z80EX_CONTEXT*c,uint16_t a,void*u){(void)c;(void)a;(void)u;return 255;}
static void pw(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)a;(void)v;(void)u;}
static uint8_t ir(Z80EX_CONTEXT*c,void*u){(void)c;(void)u;return 255;}
static void word(unsigned a,unsigned v){memory[a]=v;memory[a+1]=v>>8;}
static void call(unsigned pc,unsigned stop){
    word(0x8b7e,65535);z80ex_set_reg(cpu,regPC,pc);z80ex_set_reg(cpu,regSP,0x8b7e);
    unsigned count=0;while(z80ex_get_reg(cpu,regPC)!=stop && z80ex_get_reg(cpu,regPC)!=65535){
        if(count++>=100000){fprintf(stderr,"native call %04x stuck at %04x\n",pc,z80ex_get_reg(cpu,regPC));assert(0);}z80ex_step(cpu);
    }
}
static void load(const char *base,const char*name,uint8_t *out,unsigned n){
    char path[1024];snprintf(path,sizeof path,"%s/%s",base,name);FILE*f=fopen(path,"rb");assert(f);assert(fread(out,1,n,f)==n);fclose(f);
}
static void init(void){
    memset(memory,0,sizeof memory);memcpy(memory,cpu0,sizeof cpu0);
    ArcadeInitStage(1);ArcadeEnemiesInit();ArcadeRocksInit();ArcadeCombatInit();ArcadeLifeInit();ArcadeProgressInit();ArcadeFruitInit();
    for(unsigned i=0;i<8;i++){
        uint8_t *e=arcade_enemies+i*E_SIZE;e[E_CONTROL]=128;e[E_SPRITE]=0x20;e[E_STATE]=0;
        memory[0x8528+i*16]=128;memory[0x852b+i*16]=0x20;
    }
    /* A popped first actor, an inactive chasing ghost, then a live actor.
     * Prefix flag clearing must wait for the shared score popup to finish. */
    uint8_t *e=arcade_enemies;e[E_STATE]=32;e[E_SPRITE]=0x82;e[E_X]=49;e[E_Y]=64;
    arcade_inflate[0]=22;arcade_enemies[E_SIZE+E_CONTROL]=192;arcade_enemies[2*E_SIZE+E_CONTROL]=0;
    memory[0x8525]=32;memory[0x8529]=49;memory[0x852a]=64;memory[0x852b]=0x82;memory[0x8531]=22;
    memory[0x8538]=192;memory[0x8548]=0;memory[0x98f7]=1;
    arcade_fruit[F_STATE]=F_MONSTER_POPUP;
    arcade_popup[1]=1;
    memory[0x8400]=0xf8;memory[0x8410]=1;memory[0x9822]=2;memory[0x8629]=8;
}
static void compare(void){
    assert(arcade_popup[0]==memory[0x98f6] && arcade_popup[1]==memory[0x98f7]);
    assert(arcade_popup[2]==memory[0x98fe] && arcade_popup[3]==memory[0x98ff]);
    assert(!!memory[0x98f7]==!!(arcade_fruit[F_STATE]&(F_POPUP|F_MONSTER_POPUP)));
    for(unsigned i=0;i<3;i++)assert(memory[0x8528+i*16]==ArcadeEnemyControl(arcade_enemies+i*E_SIZE));
}
int main(int argc,char **argv){
    assert(argc==2);char chip[16];for(unsigned i=0;i<4;i++){snprintf(chip,sizeof chip,"dd1a.%u",i+1);load(argv[1],chip,cpu0+i*4096,4096);}
    load(argv[1],"dd1a.5",cpu1,4096);load(argv[1],"dd1a.6",cpu1+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);
    for(unsigned overlap=0;overlap<2;overlap++){
        init();
        for(unsigned tick=0;tick<44;tick++){
            if(overlap && tick==6){
                /* A fruit popup expires while a monster pop is still live. */
                memcpy(memory,cpu1,sizeof cpu1);memory[0x87f0]=64;memory[0x87ef]=3;
                arcade_game_state[G_ESCAPE]=64;arcade_fruit[F_REMAIN]=3;arcade_fruit[F_STATE]|=F_POPUP;
                call(0x19e3,65535);ArcadeFruitFrame();compare();memcpy(memory,cpu0,sizeof cpu0);
            }
            if(!(tick&1)){
                z80ex_set_reg(cpu,regHL,0x8525);call(0x2339,65535);ArcadeEnemyUpdate(0);compare();
            }
            /* Gate is evaluated before the next actor update in real play. */
            call(0x0949,0x09e6);assert(!ArcadeRoundClear(0));compare();
            if(tick==20){assert(arcade_enemies[E_SPRITE]==0x32);assert(memory[0x98f7]!=0);assert(arcade_enemies[E_SIZE+E_CONTROL]&64);}
        }
        assert(memory[0x98f7]==0 && !(arcade_enemies[E_SIZE+E_CONTROL]&64));
    }
    z80ex_destroy(cpu);puts("PASS: 88 native popup/gate fields, hidden-monster popup wait and fruit overlap");
}
'''
with tempfile.TemporaryDirectory(prefix='digdug-popup-oracle-') as temp:
    source = Path(temp) / 'popup.c'
    executable = Path(temp) / 'popup'
    source.write_text(C)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',
                    '-DDD_GAME_HOST','-DDD_GAME_COMBAT','-DDD_GAME_ROCKS','-DDD_GAME_LIFE',
                    '-DDD_GAME_PROGRESS','-DDD_GAME_FRUIT','-I'+str(ARCADE),'-I'+str(PREFIX/'include'),str(source),
                    *[str(ARCADE/name) for name in ('game_core.c','enemy_core.c','rock_core.c','combat_core.c','life_core.c','progress_core.c','fruit_core.c')],
                    '-L'+str(PREFIX/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(PREFIX/'lib/x86_64-linux-gnu'),
                    '-lz80ex','-o',str(executable)],check=True)
    subprocess.run([str(executable),str(ROOT/'assets/arcade')],check=True)
