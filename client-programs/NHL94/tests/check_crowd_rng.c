/* Consecutive original-ROM crowd state/RNG transitions; drawing is deliberately omitted. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
extern uint32_t model_fault;
static uint8_t*ro;static unsigned ro_bytes;
int __flash_read(unsigned off,void*p,unsigned n){if(off<0x40000||off-0x40000>ro_bytes||n>ro_bytes-(off-0x40000))return -1;memcpy(p,ro+off-0x40000,n);return 0;}
static unsigned word(const uint8_t*p){return p[0]|(unsigned)p[1]<<8;}
int main(int argc,char**argv){
 if(argc!=3)return 2;FILE*f=fopen(argv[1],"rb");if(!f)return 2;fseek(f,0,SEEK_END);ro_bytes=ftell(f);rewind(f);ro=malloc(ro_bytes);if(fread(ro,1,ro_bytes,f)!=ro_bytes)return 2;fclose(f);
 f=fopen(argv[2],"rb");uint8_t h[12];if(!f||fread(h,1,12,f)!=12||memcmp(h,"NH94CW01",8)||word(h+8)!=sizeof(g)||word(h+10)!=512||fread(&g,1,sizeof(g),f)!=sizeof(g))return 2;
 native_ro_prepare();unsigned errors=0,checked=0,steps=word(h+10),first=steps;
 for(unsigned i=0;i<steps;i++){
  uint8_t expected[130];if(fread(expected,1,130,f)!=130)return 2;
  showcrowd();uint16_t got[65];memcpy(got,g.seed,4);memcpy(got+2,g.crowdanim,42);memcpy(got+23,g.crowdanimtime,42);memcpy(got+44,g.crowdanimstep,42);
  for(unsigned k=0;k<65;k++){checked++;if(got[k]!=word(expected+k*2)){if(first==steps)first=i;if(errors<10)fprintf(stderr,"step=%u field=%u got=%04x want=%04x\n",i,k,got[k],word(expected+k*2));errors++;}}
  if(model_fault)break;
 }
 if(fgetc(f)!=EOF)return 2;fclose(f);free(ro);
 printf("{\"passed\":%s,\"consecutive_calls\":%u,\"state_restorations\":1,\"words_checked\":%u,\"word_mismatches\":%u,\"first_mismatch_call\":%u,\"model_fault\":%u}\n",errors||model_fault?"false":"true",steps,checked,errors,first,model_fault);return errors||model_fault?1:0;
}
