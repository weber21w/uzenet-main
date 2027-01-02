/* Continuous numeric original-ROM reference with recorded clocks and NMI positions.
 * Only the initial gameplay state is restored. No audio is generated; resource IDs, byte counts and lifetime state only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
extern uint32_t model_ro_base,model_fault;
extern uint8_t host_input[28],native_initialized,native_humans,native_start_block;
extern uint8_t native_finished,native_period_pending,native_pause_state,native_field_phase;
extern uint16_t native_music_left,native_stream_left;
void native_stream_restore(uint16_t);
void native_control_restore(uint16_t);
void native_timing_restore(uint8_t);
void native_fieldticks(uint16_t);
void nhl_replay_native_step(void);
static uint8_t *ro;static unsigned ro_bytes;
int __flash_read(unsigned off,void*p,unsigned n){if(off<0x40000||off-0x40000>ro_bytes||n>ro_bytes-(off-0x40000))return -1;memcpy(p,ro+off-0x40000,n);return 0;}
static unsigned word(const uint8_t*p){return p[0]|(unsigned)p[1]<<8;}
static unsigned dword(const uint8_t*p){return word(p)|word(p+2)<<16;}
static uint32_t locked[512][3],cost[8192][4],calls[1024][3];
static unsigned nlocked,ncost,ncalls,used_locked,used_cost,used_calls;
static uint32_t resource_calls[8192][5];
static unsigned resource_count,resource_used,nmi_depth;
void nhl_replay_nmi_enter(void){nmi_depth++;}
void nhl_replay_nmi_exit(void){if(!nmi_depth)exit(3);nmi_depth--;}
static uint16_t input_samples[20][6],nmi_pads[32768][6];
static unsigned nmi_pad_count,nmi_pad_used;
static unsigned input_reads;
static unsigned active,phase_frame,phase_vcount,queue_count;static uint16_t raw[5];
static void tick_to(unsigned target){unsigned gap=(uint16_t)(target-g.Vcount[0]);if(gap>1000){fprintf(stderr,"bad clock gap %u phase%u\n",gap,phase_frame);exit(3);}native_fieldticks(gap);}
void nhl_replay_field_end(void){
 if(nmi_pad_used>=nmi_pad_count||nmi_pads[nmi_pad_used][0]!=g.Vcount[0]){fprintf(stderr,"missing NMI input field %u phase%u\n",g.Vcount[0],phase_frame);exit(3);}
 memcpy(g.PadRaw1,nmi_pads[nmi_pad_used++]+1,10);
}
void nhl_replay_input(unsigned stage){
 if(stage!=input_reads||stage>=20){fprintf(stderr,"bad input read order %u/%u\n",stage,input_reads);exit(3);}
 input_reads++;tick_to(input_samples[stage][0]);memcpy(g.PadRaw1,input_samples[stage]+1,10);
}
void nhl_replay_phase_enter(void){active=1;queue_count=0;tick_to(phase_vcount);memcpy(g.PadRaw1,raw,sizeof(raw));}
unsigned nhl_replay_queue_before(unsigned sound){
 if(!active)return 0;
 if(!nmi_depth){
  unsigned at=resource_used;
  while(at<resource_count&&resource_calls[at][0]==phase_frame&&resource_calls[at][4])at++;
  if(at==resource_count||resource_calls[at][0]!=phase_frame||resource_calls[at][3]!=sound){fprintf(stderr,"main resource call order frame%u id%u next frame%u id%u\n",phase_frame,sound,at<resource_count?resource_calls[at][0]:0,at<resource_count?resource_calls[at][3]:0);exit(3);}
  tick_to(resource_calls[at][2]);
 }
 unsigned ordinal=++queue_count;
 if(resource_used>=resource_count||resource_calls[resource_used][0]!=phase_frame||resource_calls[resource_used][1]!=ordinal||resource_calls[resource_used][3]!=sound||resource_calls[resource_used][4]!=(nmi_depth!=0)||resource_calls[resource_used][2]!=g.Vcount[0]){fprintf(stderr,"resource call mismatch frame%u ordinal%u id%u vc%u depth%u\n",phase_frame,ordinal,sound,g.Vcount[0],nmi_depth);exit(3);}
 resource_used++;
 if(used_locked<nlocked&&locked[used_locked][0]<phase_frame){fprintf(stderr,"missed locked event\n");exit(3);}
 if(used_locked==nlocked||locked[used_locked][0]!=phase_frame||locked[used_locked][2]!=ordinal)return 0;
 tick_to((uint16_t)(locked[used_locked++][1]-1));return 1;
}
void nhl_replay_queue_locked(unsigned tick){if(tick)native_fieldticks(1);}
void nhl_replay_cost(unsigned tag){
 if(!active||used_cost==ncost)return;
 if(cost[used_cost][0]<phase_frame){fprintf(stderr,"missed arithmetic event\n");exit(3);}
 if(cost[used_cost][0]!=phase_frame||cost[used_cost][2]!=tag||cost[used_cost][3]!=g.curobj)return;
 tick_to(cost[used_cost++][1]);
}
void nhl_replay_boundary(unsigned kind){
 if(!active||used_calls==ncalls)return;
 if(calls[used_calls][0]<phase_frame){fprintf(stderr,"missed call event frame%u kind%u; expected frame%u kind%u vc%u at%u/%u\n",phase_frame,kind,calls[used_calls][0],calls[used_calls][1],calls[used_calls][2],used_calls,ncalls);exit(3);}
 if(calls[used_calls][0]!=phase_frame||calls[used_calls][1]!=kind)return;
 tick_to(calls[used_calls++][2]);
}
static struct {char name[33];unsigned at,n;} fields[256];
int main(int argc,char**argv){
 if(argc!=3)return 2;FILE*f=fopen(argv[1],"rb");if(!f)return 2;fseek(f,0,SEEK_END);ro_bytes=ftell(f);rewind(f);ro=malloc(ro_bytes);if(!ro||fread(ro,1,ro_bytes,f)!=ro_bytes)return 2;fclose(f);model_ro_base=0x40000;native_ro_prepare();
 f=fopen(argv[2],"rb");uint8_t h[32];if(!f||fread(h,1,32,f)!=32||memcmp(h,"NH94IP46",8)||word(h+8)!=sizeof(g))return 2;
 unsigned nf=word(h+10),steps=word(h+12),bytes=0;nlocked=word(h+20);ncost=word(h+22);ncalls=word(h+24);nmi_pad_count=word(h+26);resource_count=word(h+28);
 if(!nf||nf>256||!steps||nlocked>512||ncost>8192||ncalls>1024||fread(&g,1,sizeof(g),f)!=sizeof(g))return 2;
 unsigned phase_xor=(word(h+18)^g.Vcount[0])&1;
 native_music_left=word(h+14);native_control_restore(native_music_left);native_timing_restore(word(h+18));native_stream_restore(word(h+30));cf=word(h+16);
 native_initialized=native_humans=1;native_start_block=native_finished=native_period_pending=native_pause_state=0;
 for(unsigned i=0;i<nf;i++){uint8_t b[36];if(fread(b,1,36,f)!=36)return 2;memcpy(fields[i].name,b,32);fields[i].name[32]=0;fields[i].at=word(b+32);fields[i].n=word(b+34);if(fields[i].at>sizeof(g)||fields[i].n>sizeof(g)-fields[i].at)return 2;bytes+=fields[i].n;}
 if(resource_count>8192||fread(resource_calls,20,resource_count,f)!=resource_count)return 2;
 if(nmi_pad_count>32768||fread(nmi_pads,12,nmi_pad_count,f)!=nmi_pad_count)return 2;
 if(bytes>8192||fread(locked,12,nlocked,f)!=nlocked||fread(cost,16,ncost,f)!=ncost||fread(calls,12,ncalls,f)!=ncalls)return 2;
 unsigned errors=0,processed=0;uint8_t expected[8192];
 for(unsigned step=0;step<steps;step++){
  uint8_t b[28];if(fread(b,1,28,f)!=28||fread(input_samples,1,sizeof(input_samples),f)!=sizeof(input_samples)||fread(expected,1,bytes,f)!=bytes)return 2;
  phase_frame=dword(b);phase_vcount=word(b+6);queue_count=active=input_reads=0;
  for(unsigned i=0;i<5;i++)raw[i]=word(b+18+i*2);
  if(!step){active=1;UpdateBenchCheer();periodicevents();updateplayers();checkwindow();showcrowd();g.sflags&=(uint16_t)~sf2refref;}
  else{tick_to(word(b+4));memcpy(host_input,b+10,8);nhl_replay_native_step();}
  if(step&&input_reads!=20){fprintf(stderr,"input reads missing\n");return 3;}
  tick_to(word(b+8));unsigned at=0;
  for(unsigned i=0;i<nf;i++){
   for(unsigned k=0;k<fields[i].n;k++){
    unsigned mask=(!strcmp(fields[i].name,"sflags")&&!k)?0xef:0xff;
    unsigned got=!strcmp(fields[i].name,"native_stream_left")?((uint8_t*)&native_stream_left)[k]:((uint8_t*)&g)[fields[i].at+k];
    if((got^expected[at+k])&mask){if(errors<32)fprintf(stderr,"step%u frame%u %s+%u got%02x want%02x\n",step,phase_frame,fields[i].name,k,got,expected[at+k]);errors++;}
   }at+=fields[i].n;
  }
  if(native_field_phase!=((word(b+8)^phase_xor)&1)){fprintf(stderr,"field phase mismatch\n");errors++;}
  processed++;if(errors||model_fault)break;
 }
 unsigned passed=processed==steps&&!errors&&!model_fault&&used_locked==nlocked&&used_cost==ncost&&used_calls==ncalls&&nmi_pad_used==nmi_pad_count&&resource_used==resource_count;
 if(passed&&fgetc(f)!=EOF)return 2;fclose(f);free(ro);
 printf("{\"passed\":%s,\"consecutive_updates\":%u,\"state_restorations\":1,\"compared_fields\":%u,\"compared_bytes\":%u,\"byte_mismatches\":%u,\"locked_interrupts\":%u,\"arithmetic_interrupts\":%u,\"call_boundaries\":%u,\"controller_read_boundaries\":%u,\"controller_nmi_events\":%u,\"model_fault\":%u}\n",passed?"true":"false",processed,nf,processed*bytes,errors,used_locked,used_cost,used_calls,processed?20*(processed-1):0,nmi_pad_used,model_fault);return passed?0:1;
}
