/* Compare every packed RAM byte and sound callback state, not just frames. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define ClearSkidStateAndSound ReferenceClearSkid
#define ProcessFootstepAnimation ReferenceFootstep
#define ProcessSkidDeceleration ReferenceDeceleration
#include "../src/game.c"
#undef ClearSkidStateAndSound
#undef ProcessFootstepAnimation
#undef ProcessSkidDeceleration
extern void ClearSkidStateAndSound(u8);
extern void ProcessFootstepAnimation(u8);
extern void ProcessSkidDeceleration(u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 ground_result;
volatile uint16_t ground_case,ground_difference;
volatile uint32_t ground_asm_cycles,ground_c_cycles;
static uint32_t events;
static u8 active_slot;
static void event(u8 kind,u8 sound){
 events=events*109u+kind*29u+sound;
 events=events*109u+R8Array(GameObjectFootstepAnimIndex,active_slot);
 events=events*109u+R8Array(GameObjectYCoordHi,active_slot);
 events=events*109u+R8Array(GameObjectSkidDirection,active_slot);
}
void ScheduleSFX(u8 v){event(1,v);}
void SilenceSFXIfPlaying(u8 v){event(2,v);}
static uint16_t seed=783;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
int main(void){
 TCCR1B=1;
 for(ground_case=0;ground_case<8192;ground_case++){
  uint16_t pass=ground_case;
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 slot=pass%10,mode=(pass/256)%3;
  active_slot=slot;
  W8Array(GameObjectXVelocity,slot,pass);
  W8Array(GameObjectFootstepAnimTimer,slot,(pass&256)?0:next());
  W8Array(GameObjectFootstepAnimIndex,slot,(pass&512)?next():(pass>>10)&7);
  W8Array(GameObjectChargingTimer,slot,(pass&256)?0:next());
  W8Array(GameObjectSkidDirection,slot,(pass&1024)?0:next());
  memcpy(expected,ram,sizeof ram);events=0;Cpu_SetCarry(pass&1);
  uint16_t start=TCNT1;
  if(mode==0)ProcessFootstepAnimation(slot);
  else if(mode==1)ProcessSkidDeceleration(slot);
  else ClearSkidStateAndSound(slot);
  ground_asm_cycles+=(uint16_t)(TCNT1-start);uint32_t trace=events;u8 carry=Cpu_GetCarry();
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  events=0;Cpu_SetCarry(pass&1);start=TCNT1;
  if(mode==0)ReferenceFootstep(slot);
  else if(mode==1)ReferenceDeceleration(slot);
  else ReferenceClearSkid(slot);
  ground_c_cycles+=(uint16_t)(TCNT1-start);
  if(trace!=events || carry!=Cpu_GetCarry()){ground_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){ground_difference=n;goto fail;}
 }
 ground_result=0xa5;for(;;){}
fail:ground_result=0x5a;for(;;){}
}
