/* Original cadence is supplied by a fixture. Only the initial gameplay state is restored. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
extern uint32_t model_fault;
extern uint8_t host_input[28],native_initialized,native_humans,native_start_block;
extern uint8_t native_finished,native_period_pending,native_pause_state;
extern uint16_t native_music_left;
void native_control_restore(uint16_t);
void native_fieldticks(uint16_t);
void nhl_replay_native_step(void);
static uint8_t*ro;static unsigned ro_bytes;
int __flash_read(unsigned off,void*p,unsigned n){if(off<0x40000||off-0x40000>ro_bytes||n>ro_bytes-(off-0x40000))return -1;memcpy(p,ro+off-0x40000,n);return 0;}
static unsigned word(const uint8_t*p){return p[0]|(unsigned)p[1]<<8;}
static unsigned dword(const uint8_t*p){return word(p)|(word(p+2)<<16);}
static struct {uint32_t frame;uint16_t vcount,queue;} events[64];
static unsigned event_count,event_used,phase_frame,queue_count,replay_active,phase_vcount;
static uint16_t raw_input[5];
static void tick_to(unsigned target){unsigned n=(uint16_t)(target-g.Vcount[0]);if(n>1000){fprintf(stderr,"Clock replay gap too large: %u\n",n);exit(3);}native_fieldticks(n);}
void nhl_replay_phase_enter(void){replay_active=1;queue_count=0;tick_to(phase_vcount);memcpy(g.PadRaw1,raw_input,sizeof(raw_input));}
unsigned nhl_replay_queue_before(void){
 if(!replay_active)return 0;queue_count++;
 if(event_used<event_count&&events[event_used].frame<phase_frame){fprintf(stderr,"Missed interrupt event\n");exit(3);}
 if(event_used>=event_count||events[event_used].frame!=phase_frame||events[event_used].queue!=queue_count)return 0;
 tick_to((uint16_t)(events[event_used].vcount-1));event_used++;return 1;
}
void nhl_replay_queue_locked(unsigned tick){if(tick)native_fieldticks(1);}
static struct {char name[33];unsigned at,n;} fields[256];
int main(int argc,char**argv){
 if(argc!=3)return 2;
 FILE*f=fopen(argv[1],"rb");if(!f)return 2;fseek(f,0,SEEK_END);ro_bytes=ftell(f);rewind(f);ro=malloc(ro_bytes);if(fread(ro,1,ro_bytes,f)!=ro_bytes)return 2;fclose(f);native_ro_prepare();
 f=fopen(argv[2],"rb");uint8_t h[20];if(!f||fread(h,1,20,f)!=20||memcmp(h,"NH94CT01",8)||word(h+8)!=sizeof(g))return 2;
 unsigned nfields=word(h+10),steps=word(h+12);event_count=word(h+16);if(nfields>256||!nfields||steps!=1000||event_count>64||fread(&g,1,sizeof(g),f)!=sizeof(g))return 2;
 native_music_left=word(h+14);native_control_restore(native_music_left);cf=word(h+18);
 native_initialized=native_humans=1;native_start_block=native_finished=native_period_pending=native_pause_state=0;
 unsigned bytes_per_step=0;
 for(unsigned i=0;i<nfields;i++){
  uint8_t b[38];if(fread(b,1,38,f)!=38)return 2;memcpy(fields[i].name,b,32);fields[i].name[32]=0;fields[i].at=word(b+32);fields[i].n=word(b+34);
  if(fields[i].at>sizeof(g)||fields[i].n>sizeof(g)-fields[i].at)return 2;bytes_per_step+=fields[i].n;
 }
 if(bytes_per_step>8192)return 2;
 for(unsigned i=0;i<event_count;i++){uint8_t b[8];if(fread(b,1,8,f)!=8)return 2;events[i].frame=dword(b);events[i].vcount=word(b+4);events[i].queue=word(b+6);}
 unsigned errors=0,processed=0;uint8_t expected[8192];
 for(unsigned step=0;step<steps;step++){
  uint8_t b[28];if(fread(b,1,28,f)!=28||fread(expected,1,bytes_per_step,f)!=bytes_per_step)return 2;
  phase_frame=dword(b);phase_vcount=word(b+6);queue_count=0;replay_active=0;
  for(unsigned i=0;i<5;i++)raw_input[i]=word(b+18+i*2);
  if(!step){replay_active=1;UpdateBenchCheer();periodicevents();updateplayers();checkwindow();showcrowd();g.sflags&=(uint16_t)~sf2refref;}
  else {tick_to(word(b+4));memcpy(host_input,b+10,8);nhl_replay_native_step();}
  tick_to(word(b+8));unsigned at=0;
  for(unsigned i=0;i<nfields;i++){
   for(unsigned k=0;k<fields[i].n;k++)if(((uint8_t*)&g)[fields[i].at+k]!=expected[at+k]){
    if(errors<12)fprintf(stderr,"update=%u frame=%u %s+%u got=%02x want=%02x\n",step,phase_frame,fields[i].name,k,((uint8_t*)&g)[fields[i].at+k],expected[at+k]);errors++;
   }
   at+=fields[i].n;
  }
  processed++;if(errors||model_fault)break;
 }
 unsigned passed=processed==steps&&!errors&&!model_fault&&event_used==event_count;
 if(passed&&fgetc(f)!=EOF)return 2;fclose(f);free(ro);
 printf("{\"passed\":%s,\"consecutive_updates\":%u,\"state_restorations\":1,\"compared_fields\":%u,\"compared_bytes\":%u,\"byte_mismatches\":%u,\"recorded_locked_interrupts\":%u,\"interrupts_applied\":%u,\"model_fault\":%u}\n",passed?"true":"false",processed,nfields,processed*bytes_per_step,errors,event_count,event_used,model_fault);return passed?0:1;
}
