/* Per-NMI brightness/delay observations from the supplied original ROM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
extern uint8_t native_field_phase;extern uint16_t native_music_left;extern uint32_t model_fault;
void native_fieldticks(uint16_t);void native_timing_restore(uint8_t);
int __flash_read(unsigned off,void*p,unsigned n){(void)off;(void)p;(void)n;return -1;}
static unsigned word(const uint8_t*p){return p[0]|(unsigned)p[1]<<8;}
int main(int argc,char**argv){
 if(argc!=2)return 2;FILE*f=fopen(argv[1],"rb");uint8_t h[10];if(!f||fread(h,1,10,f)!=10||memcmp(h,"NH94FT44",8))return 2;
 unsigned cases=word(h+8),errors=0,ticks=0;
 for(unsigned c=0;c<cases;c++){
  uint8_t b[10];if(fread(b,1,10,f)!=10)return 2;memset(&g,0,sizeof(g));model_fault=0;native_music_left=0;
  g.Vcount[0]=word(b);native_timing_restore(word(b+2));g.brightness=word(b+4);g.fadein=word(b+6);unsigned n=word(b+8);
  for(unsigned i=0;i<n;i++){
   uint8_t e[8];if(fread(e,1,8,f)!=8)return 2;native_fieldticks(1);unsigned got[]={g.Vcount[0],native_field_phase,g.brightness,g.fadein};
   for(unsigned k=0;k<4;k++)if(got[k]!=word(e+2*k)){if(errors<12)fprintf(stderr,"case%u field%u word%u got%u want%u\n",c,i,k,got[k],word(e+2*k));errors++;}ticks++;
  }
  if(model_fault)return 3;
 }
 if(fgetc(f)!=EOF)return 2;fclose(f);printf("{\"passed\":%s,\"cases\":%u,\"original_fields\":%u,\"words_checked\":%u,\"word_mismatches\":%u}\n",errors?"false":"true",cases,ticks,ticks*4,errors);return errors?1:0;
}
