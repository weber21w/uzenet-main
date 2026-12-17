/* Run the real mixer and real playback API. No alternate audio firmware. */
#define main unused_base_main
#include "emulator_smoke.c"
#undef main
#include <assert.h>
static unsigned mixing,phase,start,lines,decoded,refills,stopped,held,edges;
static unsigned request=255,calling,saved_pc,saved_sp,returned,serviced=255;
static unsigned expected_sound,muted_checks,blocked_checks;
static unsigned loops,boot_done,previous_pwm,initial_pwm,service_calls,lifetime_start,lifetime_fields,lifetimes,last_gain=128;
static unsigned field_index;
static uint8_t saved_regs[32],saved_flags,expected[18];
static FILE* capture;
static unsigned get16(const uint8_t*p){return p[0]|p[1]<<8;}
static void reference(cu_state_cpu_t*c){
 memcpy(expected,c->sram+AUDIO_VOICES,18);
 unsigned p=(c->sram[AUDIO_PHASE]+1)&3;
 if(p==3){held++;return;}
 uint8_t*v=expected+(p==1?9:0);unsigned next=get16(v),end=get16(v+2);
 if(!v[5]){
  if(next==end){
   if(p!=1 || !next){v[6]=v[7]=0;stopped++;return;}
   assert(v[6]==0 && v[7]==0); /* Exact cyclic codec closure, not a reset. */
   unsigned clip=AUDIO_CLIPS+8*5;next=c->crom[clip]|c->crom[clip+1]<<8;loops++;
  }
  v[4]=c->crom[next++];v[0]=next;v[1]=next>>8;v[5]=4;refills++;
 }
 --v[5];unsigned code=v[4]&3;v[4]>>=2;
 unsigned index=AUDIO_LUT+v[7]*8+code*2;
 v[6]+=c->crom[index];v[7]=c->crom[index+1];decoded++;
}
static boole audio_hook(auint pc){
 cu_state_cpu_t*c=cu_avr_get_state();
 if(!boot_done){
  unsigned pwm=c->iors[0xb3];
  if(initial_pwm<128)assert(pwm>=previous_pwm && pwm<=128 && pwm-previous_pwm<=1);
  else assert(pwm<=previous_pwm && pwm>=128 && previous_pwm-pwm<=1);
  previous_pwm=pwm;
 }
 if(pc==AUDIO_BOOT_PC){assert(c->iors[0xb3]==128);boot_done=1;}
 if(pc==AUDIO_MIX_PC){assert(boot_done && !mixing);mixing=1;phase=c->iors[30];start=cu_avr_getcycle();reference(c);}
 if(mixing && c->crom[pc*2]==0x28 && c->crom[pc*2+1]==0x9a){
  unsigned t=cu_avr_getcycle()-start;
  assert(((phase&1)&&t==60)||((phase&2)&&t==127+!!(phase&1)));edges++;
 }
 if(pc==AUDIO_RETURN_PC){
  assert(mixing);mixing=0;lines++;
  if(cu_avr_getcycle()-start!=167+!!(phase&1)+!!(phase&2)){fprintf(stderr,"MIX phase=%u selector=%u elapsed=%u expected=%u next=%u left=%u\n",phase,c->sram[AUDIO_PHASE],cu_avr_getcycle()-start,167+!!(phase&1)+!!(phase&2),get16(expected),expected[5]);abort();}
  assert(!c->iors[1]);assert(!memcmp(expected,c->sram+AUDIO_VOICES,18));
  int a=(int8_t)expected[6],b=(int8_t)expected[15];
  unsigned mixed=(uint8_t)(128+(a>>1)+((b*c->sram[AUDIO_GAIN])>>8));
  assert(c->iors[0xb3]==mixed);
  if(!returned)assert(mixed==128 && !c->sram[AUDIO_FIELDS] && !c->sram[AUDIO_GAIN]);
  if(capture)fputc(mixed,capture);
 }
 if(calling && pc==saved_pc){
  assert((c->iors[CU_IO_SPL]|c->iors[CU_IO_SPH]<<8)==saved_sp);
  memcpy(c->iors,saved_regs,32);c->iors[CU_IO_SREG]=saved_flags;calling=0;returned++;
  assert(c->sram[AUDIO_PENDING]==(request<9?request+1:255));
  serviced=request;request=255;
 }
 if(pc==AUDIO_SERVICE_PC){
  service_calls++;
  unsigned remaining=c->sram[AUDIO_FIELDS];
  assert(c->sram[AUDIO_GAIN]==(remaining<32?remaining*4:128));
  if(lifetime_fields){
   assert(c->sram[AUDIO_GAIN]<=last_gain);last_gain=c->sram[AUDIO_GAIN];
   if(!remaining){
    assert(service_calls-lifetime_start==lifetime_fields-1 && !last_gain);
    assert(!word(c,AUDIO_VOICES+9) && !word(c,AUDIO_VOICES+11));
    lifetimes++;lifetime_fields=0;
   }
  }
 }
 if(pc==AUDIO_SERVICE_PC && serviced!=255){
  if(serviced<9){
   unsigned v=AUDIO_VOICES+(expected_sound==8?9:0),clip=AUDIO_CLIPS+expected_sound*5;
   unsigned data=c->crom[clip]|c->crom[clip+1]<<8,size=c->crom[clip+2]|c->crom[clip+3]<<8;
   if(serviced==expected_sound){assert(word(c,v)==data && c->sram[v+7]==0);}
   else blocked_checks++;
   assert(word(c,v+2)==data+size && c->sram[v+8]==c->crom[clip+4]);
   if(serviced==5||serviced==6)assert(word(c,AUDIO_VOICES+9)!=word(c,AUDIO_VOICES+11));
   if(field_index>=700 && (serviced==5||serviced==6)){
    lifetime_start=service_calls;lifetime_fields=serviced==5?180:240;last_gain=128;
    assert(c->sram[AUDIO_FIELDS]==lifetime_fields-1);
   }
  }else{
   assert(word(c,AUDIO_VOICES)==word(c,AUDIO_VOICES+2));
   assert(word(c,AUDIO_VOICES+9)==word(c,AUDIO_VOICES+11));
   assert(!c->sram[AUDIO_VOICES+5]&&!c->sram[AUDIO_VOICES+14]);
  }
  serviced=255;
 }
 if(pc==AUDIO_SERVICE_PC && (c->sram[PLATFORM+16]&1)){
  assert(!word(c,AUDIO_VOICES) && !word(c,AUDIO_VOICES+9));
  assert(!c->sram[AUDIO_VOICES+5] && !c->sram[AUDIO_VOICES+14]);muted_checks++;
 }
 if(!calling && request!=255 && pc==UPDATE_PC){
  saved_pc=pc;saved_sp=c->iors[CU_IO_SPL]|c->iors[CU_IO_SPH]<<8;
  memcpy(saved_regs,c->iors,32);saved_flags=c->iors[CU_IO_SREG];
  unsigned sp=saved_sp;c->sram[(sp--)&4095]=pc;c->sram[(sp--)&4095]=pc>>8;
  c->iors[CU_IO_SPL]=sp;c->iors[CU_IO_SPH]=sp>>8;
  c->iors[24]=request;c->pc=request<9?AUDIO_PLAY_PC:AUDIO_STOP_PC;calling=1;
 }
 return FALSE;
}
int main(int argc,char**argv){
 assert(argc==4 && load_hex(argv[1]));
 memset(&headless_esp,0,sizeof headless_esp);memset(cu_avr_get_state()->eepr,255,2048);
 cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();cu_avr_set_execution_hook(audio_hook);
 initial_pwm=previous_pwm=(unsigned)atoi(argv[3]);cu_avr_get_state()->iors[0xb3]=initial_pwm;
 /* Emulate stale RAM from a bootloader or a previous game. CRT must clear it. */
 memset(cu_avr_get_state()->sram+AUDIO_VOICES,0xa5,18);
 cu_avr_get_state()->sram[AUDIO_PENDING]=cu_avr_get_state()->sram[AUDIO_GAIN]=cu_avr_get_state()->sram[AUDIO_FIELDS]=0xa5;
 capture=fopen(argv[2],"wb");assert(capture);
 for(unsigned f=0;f<1160;f++){
  field_index=f;
  if(f>=60 && f<600 && (f-60)%60==0)expected_sound=request=(f-60)/60;
  if(f==620)request=9;
  if(f==640)expected_sound=request=5;
  if(f==644){request=2;expected_sound=5;}
  if(f==646){request=4;expected_sound=5;}
  if(f==650)cu_avr_get_state()->sram[PLATFORM+16]|=1;
  if(f==656)cu_avr_get_state()->sram[PLATFORM+16]&=~1;
  if(f==660)expected_sound=request=2;
  if(f==662)expected_sound=request=0;
  if(f==664)expected_sound=request=1;
  if(f==666){request=3;expected_sound=1;}
  if(f==668)expected_sound=request=4;
  if(f==670)expected_sound=request=5;
  if(f==672){request=7;expected_sound=5;}
  if(f==676)request=9;
  if(f==700)expected_sound=request=5;
  if(f==900)expected_sound=request=6;
  unsigned rows;uint32_t cycles;run_frame(&rows,&cycles);
  if(f>60 && (rows!=262 || cycles!=476840)){fprintf(stderr,"FIELD f=%u rows=%u cycles=%u\n",f,rows,cycles);abort();}
 }
 fclose(capture);
 assert(boot_done && lifetimes==2 && loops>=8 && returned==23 && blocked_checks==4 && muted_checks>=5 && decoded>10000 && refills>1000 && stopped>1000 && held>1000 && edges>1000);
 printf("PASS ADPCM: startup PWM %u to 128, silent voices; %u exact cyclic wraps; 3s/4s lifetimes and fade; %u mixer calls; exact sync, 172-cycle HSync, r1=0, API, priorities, mute and PWM oracle\n",initial_pwm,loops,lines);
 return 0;
}
