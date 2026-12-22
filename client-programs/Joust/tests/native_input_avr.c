/* Full input routine, real flap/clear-skid bodies, recording SFX endpoints. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define ProcessPlayerInput ReferenceInput
#define ApplyBirdFlapPhysics ReferenceFlap
#define ClearSkidStateAndSound ReferenceClearSkid
#include "../src/game.c"
#undef ProcessPlayerInput
#undef ApplyBirdFlapPhysics
#undef ClearSkidStateAndSound
extern void ProcessPlayerInput(u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 input_result;
volatile uint16_t input_case,input_difference;
volatile uint32_t input_asm_cycles,input_c_cycles;
static uint32_t events;
static u8 active_slot;
static void event(u8 kind,u8 sound){
 events=events*109u+kind*29u+sound;
 events=events*109u+R8Array(GameObjectFootstepAnimIndex,active_slot);
 events=events*109u+R8Array(GameObjectYCoordHi,active_slot);
 events=events*109u+R8Array(GameObjectSkidDirection,active_slot);
 events=events*109u+R8Array(GameObjectXVelocity,active_slot);
 events=events*109u+R8Array(GameObjectInAir,active_slot);
 /* Exercise the ABI: callbacks may overwrite these pointer registers. */
 __asm__ __volatile__("ldi r26,0x55\n\tldi r27,0xaa\n\tldi r30,0x33\n\tldi r31,0xcc":::"r26","r27","r30","r31");
}
void ScheduleSFX(u8 v){event(1,v);}
void SilenceSFXIfPlaying(u8 v){event(2,v);}
static uint16_t seed=3571;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static const u8 joys[4] PROGMEM={255,0x77,0xbb,0x33};
static const u8 skids[4] PROGMEM={0,1,255,128};
int main(void){
 TCCR1B=1;
 for(input_case=0;input_case<8192;input_case++){
  uint16_t pass=input_case;
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 slot=(pass>>8)&1;
  active_slot=slot;
  W8Array(GameObjectXVelocity,slot,pass);
  W8Array(ObjectBirdLevelAndType,slot,(pass>>10)%5);
  W8Array(GameObjectState,slot,State_Normal);
  W8Array(GameObjectInAir,slot,0);
  W8Array(P0JoyDelay,slot,0);
  W8Array(GameObjectDirection,slot,next());
  W8Array(GameObjectSkidDirection,slot,pgm_read_byte(skids+((pass>>11)&3)));
  W8(SWCHA,pgm_read_byte(joys+((pass>>9)&3)));
  u8 fire=next();
  W8Array(P0CurrentFire,slot,fire);W8Array(P0FireDebounce,slot,fire);
#ifndef INPUT_GROUND_SWEEP
  u8 mode=(pass>>9)&7;
  W8(SWCHA,next());
  if(mode==1 || mode==2 || mode==4){
   fire=mode==1?128:0;
   W8Array(P0CurrentFire,slot,fire);W8Array(P0FireDebounce,slot,fire^128);
  }
  if(mode==3)W8Array(GameObjectInAir,slot,1);
  if(mode==4)W8Array(GameObjectState,slot,State_TrollHasBird);
  if(mode==5)W8Array(P0JoyDelay,slot,(pass&1)?1:next());
  if(mode>=6){
   W8Array(P0FireDebounce,slot,next());
   W8Array(GameObjectInAir,slot,next());
   W8Array(P0JoyDelay,slot,next());
   W8Array(GameObjectSkidDirection,slot,next());
  }
#endif
  memcpy(expected,ram,sizeof ram);events=0;Cpu_SetCarry(pass&1);
  uint16_t start=TCNT1;ProcessPlayerInput(slot);
  input_asm_cycles+=(uint16_t)(TCNT1-start);uint32_t trace=events;u8 carry=Cpu_GetCarry();
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  events=0;Cpu_SetCarry(pass&1);start=TCNT1;ReferenceInput(slot);
  input_c_cycles+=(uint16_t)(TCNT1-start);
  if(trace!=events || carry!=Cpu_GetCarry()){input_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){input_difference=n;goto fail;}
 }
 input_result=0xa5;for(;;){}
fail:input_result=0x5a;for(;;){}
}
