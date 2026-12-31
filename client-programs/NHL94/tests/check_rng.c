/* Original-ROM RNG outputs, including zero-seed edges and a continuous sequence. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
int __flash_read(unsigned off,void*p,unsigned n){return -1;}
static unsigned word(const uint8_t*p){return p[0]|(unsigned)p[1]<<8;}
int main(int argc,char**argv){
 if(argc!=2)return 2;
 FILE*f=fopen(argv[1],"rb");uint8_t h[12],b[12];if(!f||fread(h,1,12,f)!=12||memcmp(h,"NH94RG01",8))return 2;
 unsigned count=word(h+8)|(word(h+10)<<16),errors=0,continuous=0,edges=0;
 if(count!=576)return 2;
 for(unsigned i=0;i<count;i++){
  if(fread(b,1,12,f)!=12)return 2;
  if(i<=64){g.seed[0]=word(b);g.seed[1]=word(b+2);}
  else {continuous++;if(g.seed[0]!=word(b)||g.seed[1]!=word(b+2))errors++;}
  if(!word(b)||!word(b+2))edges++;
  unsigned r=RandomWord(),carry=((unsigned)g.seed[0]+g.seed[1])>>16;
  if(g.seed[0]!=word(b+4)||g.seed[1]!=word(b+6)||r!=word(b+8)||carry!=word(b+10)){
   if(errors<12)fprintf(stderr,"case %u in=%04x:%04x got=%04x:%04x/%04x/%u expected=%04x:%04x/%04x/%u\n",i,word(b+2),word(b),g.seed[1],g.seed[0],r,carry,word(b+6),word(b+4),word(b+8),word(b+10));errors++;
  }
 }
 if(fgetc(f)!=EOF)return 2;fclose(f);
 printf("{\"passed\":%s,\"original_calls\":%u,\"zero_seed_cases\":%u,\"continuous_calls_after_initialization\":%u,\"mismatches\":%u}\n",errors?"false":"true",count,edges,continuous,errors);
 return errors?1:0;
}
