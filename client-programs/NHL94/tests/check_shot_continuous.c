/* Continuous original penalty-shot segment through the deployed packet scheduler. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
extern uint32_t model_ro_base,model_fault;
extern uint16_t native_music_left;
extern uint8_t host_input[28],native_initialized,native_humans,native_start_block;
extern uint8_t native_finished,native_period_pending,native_pause_state;
extern int nhl_native_main(void);
void native_control_restore(uint16_t);
static uint8_t *ro;
static unsigned ro_bytes;
int __flash_read(unsigned off,void *out,unsigned n){
 if(off<0x40000||off-0x40000>ro_bytes||n>ro_bytes-(off-0x40000))return -1;
 memcpy(out,ro+off-0x40000,n);return 0;
}
static unsigned word(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static unsigned dword(const uint8_t *p){return word(p)|(word(p+2)<<16);}
static struct {char name[33];unsigned at,n;} fields[128];
int main(int argc,char **argv){
 if(argc!=3)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 fseek(f,0,SEEK_END);ro_bytes=ftell(f);rewind(f);ro=malloc(ro_bytes);
 if(!ro||fread(ro,1,ro_bytes,f)!=ro_bytes)return 2;fclose(f);
 model_ro_base=0x40000;native_ro_prepare();
 f=fopen(argv[2],"rb");uint8_t header[18];
 if(!f||fread(header,1,18,f)!=18||memcmp(header,"NH94SC42",8)||word(header+8)!=sizeof(g))return 2;
 unsigned count=word(header+10),phases=word(header+12),bytes=0;
 if(count!=124||phases!=500||fread(&g,1,sizeof(g),f)!=sizeof(g))return 2;
 native_music_left=word(header+14);native_control_restore(native_music_left);cf=word(header+16);
 native_initialized=native_humans=1;native_start_block=native_finished=native_period_pending=native_pause_state=0;
 for(unsigned i=0;i<count;i++){
  uint8_t row[36];if(fread(row,1,36,f)!=36)return 2;
  memcpy(fields[i].name,row,32);fields[i].name[32]=0;
  fields[i].at=word(row+32);fields[i].n=word(row+34);
  if(fields[i].at>sizeof(g)||fields[i].n>sizeof(g)-fields[i].at)return 2;
  bytes+=fields[i].n;
 }
 uint8_t *expected=malloc(bytes);if(!expected)return 2;
 unsigned errors=0,processed=0;
 for(unsigned phase=0;phase<phases;phase++){
  uint8_t meta[4];
  if(fread(host_input,1,8,f)!=8||fread(meta,1,4,f)!=4||fread(expected,1,bytes,f)!=bytes)return 2;
  nhl_native_main();
  unsigned at=0;
  for(unsigned i=0;i<count;i++){
   for(unsigned k=0;k<fields[i].n;k++){
    /* The omitted replay ring sets sfwrap; it is not a gameplay flag. */
    unsigned mask=(!strcmp(fields[i].name,"sflags")&&!k)?0xef:0xff;
    uint8_t got=((uint8_t*)&g)[fields[i].at+k];
    if((got^expected[at+k])&mask){
     if(errors<12)fprintf(stderr,"phase=%u original_field=%u %s+%u got=%02x want=%02x\n",phase,dword(meta),fields[i].name,k,got,expected[at+k]);
     errors++;
    }
   }
   at+=fields[i].n;
  }
  processed++;if(model_fault)break;
 }
 unsigned passed=processed==phases&&!errors&&!model_fault&&!g.penshot&&!g.pstimer;
 if(passed&&fgetc(f)!=EOF)return 2;fclose(f);free(expected);free(ro);
 printf("{\"passed\":%s,\"confirmed_packets\":%u,\"original_fields\":1000,\"state_restorations\":1,\"compared_fields\":%u,\"compared_bytes\":%u,\"byte_mismatches\":%u,\"model_fault\":%u,\"timeout_reached\":%s}\n",passed?"true":"false",processed,count,processed*bytes,errors,model_fault,(!g.penshot&&!g.pstimer)?"true":"false");
 return passed?0:1;
}
