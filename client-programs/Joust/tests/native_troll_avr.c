/* Complete independent C troll oracle, with adversarial sound callbacks. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#include "../src/game.c"
#define TrollAiLogic ReferenceTroll
#include "../src/troll.c"
#undef TrollAiLogic
extern void TrollAiLogic(void);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result;
volatile uint16_t enemy_case,enemy_difference;
volatile uint32_t enemy_asm_cycles,enemy_c_cycles;
static uint16_t seed=9271;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static uint32_t events;
static u8 callback_mutate;
void ScheduleSFX(u8 sound){
 events=events*109u+sound;
 events=events*109u+R8(TrollState);
 events=events*109u+R8(TrollXCoord);
 events=events*109u+R8(TrollYCoord);
 events=events*109u+R8(TrollTargetIndex);
 events=events*109u+R8(TrollGfxOffset);
 events=events*109u+Cpu_GetCarry();
 if(callback_mutate){
  for(u8 x=0;x<10;x++)W8Array(GameObjectYCoordHi,x,(u8)(R8Array(GameObjectYCoordHi,x)+7));
  W8(TrollYCoord,(u8)(R8(TrollYCoord)-5));
  W8(TrollTargetIndex,255);
 }
 __asm__ __volatile__("ldi r18,0x77\n\tldi r22,0x66\n\tldi r24,0x44\n\tldi r26,0x55\n\tldi r27,0xaa\n\tldi r30,0x33\n\tldi r31,0xcc":::"r18","r22","r24","r26","r27","r30","r31");
}
int main(void){
 TCCR1B=1;
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;
  u8 slot=(pass>>4)%10,minimum=pass>>5;
  callback_mutate=(pass>>8)&1;
  W8(Level,(pass&1024)?(u8)(pass>>4):3);
  W8(Difficulty,(pass&512)?(u8)(pass>>3):1);
  W8(TrollMinimumTargetYCoord,minimum);
  W8(TrollMinimumGrabYCoord,pass>>4);
  W8(TrollYCoord,pass);
  W8(TrollPullingVelocity,pass>>3);
  W8(TrollTargetIndex,(pass&8)?(u8)pass:slot);
  for(u8 n=0;n<10;n++){
   W8Array(GameObjectState,n,(pass&16)?State_Normal:next());
   W8Array(GameObjectAlive,n,(pass&32)?0:next());
   W8Array(GameObjectYCoordHi,n,(u8)(minimum+n-slot));
   W8Array(GameObjectXCoordHi,n,(pass&64)?(u8)pass:0);
  }
  /* A valid selected bird, then invalidate one criterion or probe its edge. */
  W8Array(GameObjectState,slot,State_Normal);
  W8Array(GameObjectAlive,slot,1);
  W8Array(GameObjectYCoordHi,slot,minimum);
  W8Array(GameObjectXCoordHi,slot,0x32);
  switch(pass&7){
   case 0: W8Array(GameObjectState,slot,pass>>3);break;
   case 1: W8Array(GameObjectAlive,slot,0);break;
   case 2: W8Array(GameObjectYCoordHi,slot,(u8)(minimum-1));break;
   case 3: W8Array(GameObjectXCoordHi,slot,0x33);break;
   case 4: W8Array(GameObjectXCoordHi,slot,0xa3);break;
   case 5: W8Array(GameObjectXCoordHi,slot,0xa4);break;
   case 6: W8Array(GameObjectYCoordHi,slot,pass);break;
  }
  W8Array(GameObjectYVelocityLo,slot,pass);
  W8Array(GameObjectYVelocityHi,slot,pass>>4);
#if defined(ENEMY_SEARCH_TEST)
  W8(TrollState,TrollState_Hiding);
#elif defined(ENEMY_AIR_TEST)
  W8(TrollState,128|(pass>>3));
#elif defined(ENEMY_HOLDING_TEST)
  W8(TrollState,TrollState_Holding);
  /* More grab/start-jump coverage, including wrapped Y and the holding &&. */
  if(pass&2048)W8Array(GameObjectYCoordHi,slot,pass);
#else
  u8 state=2+(pass%126);W8(TrollState,state);
#endif
  u8 carry=(pass>>7)&1;
  memcpy(expected,ram,sizeof ram);Cpu_SetCarry(carry);events=0;
  uint16_t start=TCNT1;TrollAiLogic();
  enemy_asm_cycles+=(uint16_t)(TCNT1-start);u8 final_carry=Cpu_GetCarry();uint32_t asm_events=events;
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  Cpu_SetCarry(carry);events=0;start=TCNT1;ReferenceTroll();
  enemy_c_cycles+=(uint16_t)(TCNT1-start);
  if(final_carry!=Cpu_GetCarry() || events!=asm_events){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
