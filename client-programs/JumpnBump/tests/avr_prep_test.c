#include <stdint.h>
#include <avr/io.h>
#include <string.h>
#include "gameplay/jnb_prep.h"
volatile uint8_t sync_pulse,sync_phase,first_render_line,sync_flags,jnb_un_stage;
volatile uint8_t core_result,prep_result;
volatile uint32_t core_cases,core_clocks[54];
extern uint8_t CheckPrepLinesAbi(void);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
extern uint16_t JnbMeasureCoreCall(void (*)(void),uint16_t,uint16_t,uint16_t);
static uint16_t clears,reads,pumps,gets,polls;
static uint8_t trigger,late,cancel,board_bad;
static void lines(uint8_t n){first_render_line=0;sync_phase=1;sync_pulse=n-10;}
uint8_t GetVsyncFlag(void){
 gets++;if(!(sync_flags&1) && ++polls>=trigger){lines(late && clears==1?70:93);sync_flags|=1;}
 return sync_flags&1;
}
void ClearVsyncFlag(void){sync_flags&=254;clears++;polls=0;}
uint16_t ReadJoypad(uint8_t index){if(index)board_bad=1;reads++;return 0xbeef;}
void JnbUzeNet_Pump(uint16_t pad){if(pad!=0xbeef)board_bad=1;pumps++;if(cancel)jnb_un_stage=4;}
static __attribute__((noinline)) uint8_t ReferenceLines(void){
 uint8_t sp=sync_pulse,first=(uint8_t)(252-first_render_line);
 if(!sync_phase)return (uint8_t)(253-first);
 if(sp>first)return sp-first;
 if(sp<=(uint8_t)(first-168))return sp+9u+(253-first);
 return 0;
}
#if JNB_STRICT_PREP
#define ADMIT JNB_PREP_ADMIT_LINES
#define PUMP 24
#else
#define ADMIT 50
#define PUMP 16
#endif
static void ReferenceWait(void){
 if(jnb_un_stage==3 && GetVsyncFlag() && ReferenceLines()>=ADMIT){ClearVsyncFlag();return;}
 do{
  ClearVsyncFlag();
  while(!GetVsyncFlag()){
   if(ReferenceLines()>=PUMP
#if JNB_STRICT_PREP
      && !GetVsyncFlag() && ReferenceLines()<92
#endif
      )JnbUzeNet_Pump(ReadJoypad(0));
  }
#if JNB_STRICT_PREP
 }while(jnb_un_stage==3 && ReferenceLines()<ADMIT);
#else
 }while(0);
#endif
 ClearVsyncFlag();
}
static void fail(uint8_t code){core_result=code;for(;;);}
static void reset(uint16_t n){
 static const uint8_t stages[]={0,3,4,6},left[]={16,23,24,49,50,69,70,89,90,91,92,93};
 jnb_un_stage=stages[n&3];lines(left[(n>>2)%12]);sync_flags=0xa0|((n>>6)&1);
 trigger=1+((n>>7)%7);late=(n>>10)&1;cancel=(n>>11)&1;
 clears=reads=pumps=gets=polls=board_bad=0;
}
int main(void){
 TCCR1B=_BV(CS10);
 const uint8_t phases[]={0,1,2,255};
 for(uint16_t f=0;f<256;f++)for(uint16_t p=0;p<256;p++)for(uint8_t q=0;q<4;q++){
  first_render_line=f;sync_pulse=p;sync_phase=phases[q];
  uint8_t expected=ReferenceLines();
  if(!CheckPrepLinesAbi() || prep_result!=expected)fail(1);
  core_cases++;
 }
 for(uint16_t n=0;n<4096;n++){
  reset(n);ReferenceWait();uint16_t ec=clears,er=reads,ep=pumps;uint8_t es=sync_flags,est=jnb_un_stage,esp=sync_pulse;
  reset(n);if(!JnbCheckCoreAbi((void (*)(void))JnbWaitFreshVsync,0,0))fail(2);
  if(clears!=ec || reads!=er || pumps!=ep || sync_flags!=es || jnb_un_stage!=est || sync_pulse!=esp || board_bad)fail(3);
  core_cases++;
 }
 for(uint16_t n=0;n<4096;n++){
  first_render_line=n>>4;sync_pulse=n;sync_phase=phases[n&3];
  core_clocks[0]+=JnbMeasureCoreCall((void (*)(void))JnbPrepLinesLeft,0,0,0);
  core_clocks[1]+=JnbMeasureCoreCall((void (*)(void))ReferenceLines,0,0,0);
  core_cases++;
 }
 core_result=165;for(;;);
}
