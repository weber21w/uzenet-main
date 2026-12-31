#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
extern int nhl_native_main(void);extern uint8_t host_input[28],snapshot[280],native_pause_state;extern uint32_t model_fault;
extern uint16_t native_wait_fields;
static uint8_t *packed;static unsigned bytes;
int __flash_read(unsigned off,void*out,unsigned n){if(off<0x40000||off-0x40000>bytes||n>bytes-(off-0x40000))return -1;memcpy(out,packed+off-0x40000,n);return 0;}
static void tick(unsigned seat,unsigned pad){memset(host_input,0,8);host_input[seat*2]=pad;host_input[seat*2+1]=pad>>8;nhl_native_main();if(model_fault){fprintf(stderr,"pause model fault %x\n",model_fault);exit(1);}}
static void press(unsigned pad){tick(0,0);tick(0,pad);}
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"pause check line %u failed\n",__LINE__);return 1;}}while(0)
int main(int argc,char**argv){
 if(argc!=2)return 2;FILE*f=fopen(argv[1],"rb");if(!f)return 2;fseek(f,0,SEEK_END);bytes=ftell(f);rewind(f);packed=malloc(bytes);if(fread(packed,1,bytes,f)!=bytes)return 2;fclose(f);
 memset(host_input,0,28);host_input[8]=1;host_input[9]=15;host_input[10]=0x34;host_input[11]=0x12;host_input[16]=4;host_input[18]=11;host_input[19]=10;host_input[21]=1;host_input[22]=1;nhl_native_main();host_input[8]=0;
 g.sflags|=sfpz;g.sfpj=0;g.pausepadidle=60;
 tick(1,0x1000);REQUIRE(g.sflags&sfpz);REQUIRE(g.sfpj==0);
 press(0x40);REQUIRE(native_pause_state==1);
 press(0x80);REQUIRE(g.goaliemode1==1&&g.goaliemode2==0);
 press(0x400);REQUIRE(native_pause_state==2);
 press(0x80);REQUIRE(g.defcontrol[0]==1&&g.defcontrol[1]==0);
 press(0x400);REQUIRE(native_pause_state==3);
 press(0x80);REQUIRE(g.tmgoalie[0]==1);
 press(0x80);REQUIRE(g.tmgoalie[0]==0xffff);
 press(0x200);REQUIRE(g.tmgoalie[0]==1);
 press(0x400);REQUIRE(native_pause_state==4);
 for(unsigned i=0;i<52;i++)g.tmpde[i]=1;
 uint16_t seed0=g.seed[0],seed1=g.seed[1],clock=g.gameclock[0];
 press(0x80);fprintf(stderr,"timeout: clock=%u stop=%u intermission=%u owner=%x menu=%u counts=%u/%u energy=%u/%u/%u\n",g.gameclock[0],g.gmclock,g.InIntermission,g.sfpj,native_pause_state,g.tmtimeouts[0],g.tmtimeouts[1],g.tmpde[0],g.tmpde[25],g.tmpde[26]);REQUIRE(!g.tmtimeouts[0]&&g.tmtimeouts[1]==1);REQUIRE(g.tmpde[0]==0x1000&&g.tmpde[25]==0x1000&&g.tmpde[26]==1);
 REQUIRE(g.seed[0]==seed0&&g.seed[1]==seed1&&g.gameclock[0]==clock);
 /* The timeout's 150-field wait now occupies real packet time. */
 for(unsigned i=0;native_wait_fields&&i<100;i++)tick(0,0);
 REQUIRE(!native_wait_fields);
 g.tmpde[0]=7;press(0x80);REQUIRE(g.tmpde[0]==7);
 for(unsigned i=0;i<21;i++)tick(0,0);REQUIRE(g.sfpj&0x8000);
 tick(1,0x1000);REQUIRE(!(g.sflags&sfpz)&&!native_pause_state);REQUIRE(g.OldVcount==g.Vcount[0]);
 puts("{\"pause_owner\":true,\"idle_transfer\":true,\"manual_goalie\":true,\"defense_control\":true,\"goalie_substitution_and_pull\":true,\"timeout_count_and_energy\":true,\"clock_and_rng_frozen\":true,\"unmapped_accesses\":0}");return 0;
}
