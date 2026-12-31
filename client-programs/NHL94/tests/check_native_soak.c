#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
extern int nhl_native_main(void);
extern unsigned char host_input[28],snapshot[280];
extern unsigned model_fault;
extern uint32_t native_ticks,native_sim_fields;
extern uint16_t native_wait_fields;
extern uint8_t native_field_phase;
static unsigned char *ro;static unsigned size;
int __flash_read(unsigned off,void *out,unsigned n){
 if(off<0x40000||off-0x40000>size||n>size-(off-0x40000))return -1;
 memcpy(out,ro+off-0x40000,n);return 0;
}
static void word(unsigned at,unsigned v){host_input[at]=v;host_input[at+1]=v>>8;}
int main(int argc,char **argv){
 if(argc!=5)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fseek(f,0,SEEK_END);size=ftell(f);rewind(f);ro=malloc(size);if(fread(ro,1,size,f)!=size)return 2;fclose(f);
 unsigned seed=strtoul(argv[2],0,0),count=strtoul(argv[3],0,0),pattern=strtoul(argv[4],0,0);
 host_input[8]=1;host_input[9]=1;word(10,seed);word(12,seed>>16);host_input[16]=4;host_input[18]=11;host_input[19]=10;host_input[21]=1;host_input[22]=2;
 const unsigned dirs[]={128,144,16,80,64,96,32,160},actions[]={0,256,1,2,0,1,256,2};
 unsigned maximum_wait=0,waiting_packets=0;
 for(unsigned tick=0;tick<count;tick++){
  unsigned pad=0;
  if(tick>180){unsigned t=tick-180;pad=dirs[(t/180)%8];if(t%60<45)pad|=actions[(t/60)%8];}
  if(pattern){seed=seed*1664525u+1013904223u;pad=dirs[(seed>>16)%8];if((seed&255)<96)pad|=actions[(seed>>24)%8];}
  unsigned raw=0;for(unsigned i=0;i<12;i++)if(pad&(1u<<i))raw|=0x8000u>>i;word(0,raw);
  nhl_native_main();host_input[8]=0;
  if(native_wait_fields>maximum_wait)maximum_wait=native_wait_fields;
  if(native_wait_fields)waiting_packets++;
  if(native_sim_fields-native_wait_fields!=native_ticks*2||native_field_phase!=(native_sim_fields&1)){
   fprintf(stderr,"field accounting tick=%u packets=%u fields=%u wait=%u phase=%u\n",tick,native_ticks,native_sim_fields,native_wait_fields,native_field_phase);return 1;
  }
  if(model_fault){fprintf(stderr,"seed=%s pattern=%u tick=%u fault=%08x period=%u clock=%u\n",argv[2],pattern,tick,model_fault,g.gsp,g.gameclock[0]);return 1;}
 }
 printf("{\"seed\":%s,\"pattern\":%u,\"passes\":%u,\"model_fault\":0,\"period\":%u,\"clock\":%u,\"maximum_wait_fields\":%u,\"packets_with_wait_credit\":%u,\"field_accounting_mismatches\":0}\n",argv[2],pattern,count,g.gsp,g.gameclock[0],maximum_wait,waiting_packets);return 0;
}
