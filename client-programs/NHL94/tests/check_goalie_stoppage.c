/* Numeric movement fixtures captured from the user-supplied original ROM.
 * Each case restores state once, then checks 240 continuous stopped-play fields. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
extern int nhl_native_main(void);
extern uint8_t host_input[28],native_initialized,native_humans,native_start_block;
extern uint8_t native_finished,native_period_pending,native_pause_state;
extern uint32_t model_ro_base,model_fault;
void native_ro_prepare(void);
static uint8_t *ro;static unsigned ro_bytes;
int __flash_read(unsigned off,void *out,unsigned n){
 if(off<0x40000||off-0x40000>ro_bytes||n>ro_bytes-(off-0x40000))return -1;
 memcpy(out,ro+off-0x40000,n);return 0;
}
static unsigned word(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
int main(int argc,char **argv){
 if(argc!=3)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;fseek(f,0,SEEK_END);ro_bytes=ftell(f);rewind(f);ro=malloc(ro_bytes);if(fread(ro,1,ro_bytes,f)!=ro_bytes)return 2;fclose(f);
 f=fopen(argv[2],"rb");if(!f)return 2;uint8_t header[22];if(fread(header,1,22,f)!=22||memcmp(header,"NH94GC01",8)||word(header+8)!=sizeof(g))return 2;
 unsigned goalie=word(header+10),pairs=word(header+12),mismatches=0;
 if(goalie>=12||pairs!=120||fread(&g,1,sizeof(g),f)!=sizeof(g))return 2;
 model_ro_base=0x40000;native_ro_prepare();g.OldVcount=g.Vcount[0];g.MusicOn=0;
 native_initialized=native_humans=1;native_start_block=native_finished=native_period_pending=native_pause_state=0;cf=0;
 memcpy(host_input,header+14,8);
 const unsigned fields[]={RAM_OFF_Xpos,RAM_OFF_Xfrac,RAM_OFF_Ypos,RAM_OFF_Yfrac,RAM_OFF_Xvel,RAM_OFF_Yvel};
 for(unsigned pair=0;pair<pairs;pair++){
  uint8_t expected[12];if(fread(expected,1,12,f)!=12)return 2;
  nhl_native_main();
  for(unsigned k=0;k<6;k++){
   unsigned got=r16(fields[k]+goalie*2),want=word(expected+k*2);
   if(got!=want){if(mismatches<12)fprintf(stderr,"pair=%u field=%04x got=%04x want=%04x\n",pair+1,fields[k],got,want);mismatches++;}
  }
  if(model_fault)return 3;
 }
 if(fgetc(f)!=EOF)return 2;fclose(f);free(ro);
 printf("{\"passed\":%s,\"wall_fields\":%u,\"confirmed_input_packets\":%u,\"movement_words_checked\":%u,\"movement_word_mismatches\":%u,\"model_fault\":%u}\n",mismatches?"false":"true",pairs*2,pairs,pairs*6,mismatches,model_fault);
 return mismatches?1:0;
}
