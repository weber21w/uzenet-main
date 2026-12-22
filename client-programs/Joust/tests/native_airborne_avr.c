/* Actual AVR airborne integration versus the portable C implementation.
 * Keep real countdown/death routines; record external spawn/score/wave calls. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define UpdateAirborneObjectPhysics ReferenceAirborne
#include "../src/physics.c"
#undef UpdateAirborneObjectPhysics
extern void UpdateAirborneObjectPhysics(u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 airborne_result;
volatile uint16_t airborne_case,airborne_difference;
volatile uint32_t airborne_asm_cycles,airborne_c_cycles;
static uint32_t events;
static void event(u8 type,u8 slot){events=events*109u+type*29u+slot;}
void SpawnNewBird(u8 x){event(1,x);event(R8Array(GameObjectState,x),R8Array(GameObjectAlive,x));W8Array(GameObjectState,x,1);}
void SetupNextLevel(void){event(2,R8(EnemyBirdCount));event(3,R8(EggsPresentCount));W8(Level,(u8)(R8(Level)+1));}
void UpdatePlayerScoreAndBonus(u8 x){event(4,x);event(R8(Temp61),R8(Temp62));}
void DeadPlayerChecks(u8 x){event(5,x);}
void SilenceSFXIfPlaying(u8 x){event(6,x);}
void ScheduleSFX(u8 x){event(7,x);}
static uint16_t seed=1187;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static const u8 heights[8] PROGMEM={15,16,178,179,186,187,0,255};
int main(void){
 TCCR1B=1;
 for(airborne_case=0;airborne_case<8192;airborne_case++){
  uint16_t pass=airborne_case;
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 slot=pass%25,type=(pass/25)%5,mode=(pass/125)%8;
  W8Array(ObjectBirdLevelAndType,slot,type);
  W8Array(GameObjectState,slot,State_Normal);
  if(mode==0 && slot<10)W8Array(GameObjectState,slot,State_TrollHasBird);
  if(mode==1 && slot<10)W8Array(GameObjectState,slot,State_Hit);
  if(mode==2 && slot>=10 && slot<13)W8Array(GameObjectState,slot,PterryState_Leaving);
  W8Array(GameObjectInAir,slot,pass&1);
  W8Array(GameObjectXVelocity,slot,pass);
  W8Array(GameObjectYCoordHi,slot,pgm_read_byte(heights+((pass>>2)&7)));
  if(mode>=4){W8Array(GameObjectYVelocityLo,slot,pass);W8Array(GameObjectYVelocityHi,slot,0);}
  if(mode==3){W8Array(GameObjectYVelocityLo,slot,pass);W8Array(GameObjectYVelocityHi,slot,255);}
  if(mode==1 || mode==2)W8Array(GameObjectXCoordHi,slot,(pass&2)?0:255);
  for(u8 n=0;n<5;n++){W8Array(BirdPhysicsIndexMinByType,n,8+n%3);W8Array(BirdPhysicsIndexMaxByType,n,n%3);}
  W8(Difficulty,(pass>>3)&3);W8(DemoMode,pass&1);
  W8(P0Lives,(pass&4)?0:255);W8(P1Lives,(pass&8)?3:128);
  W8(EnemyBirdCount,(pass>>4)&3);W8(EggsPresentCount,(pass>>6)&3);
  W8(PterryAliveCount,(pass>>8)&3);
  memcpy(expected,ram,sizeof ram);events=0;Cpu_SetCarry(pass&1);
  uint16_t start=TCNT1;UpdateAirborneObjectPhysics(slot);
  airborne_asm_cycles+=(uint16_t)(TCNT1-start);uint32_t trace=events;u8 carry=Cpu_GetCarry();
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  events=0;Cpu_SetCarry(pass&1);start=TCNT1;ReferenceAirborne(slot);
  airborne_c_cycles+=(uint16_t)(TCNT1-start);
  if(trace!=events || carry!=Cpu_GetCarry()){airborne_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){airborne_difference=n;goto fail;}
 }
 airborne_result=0xa5;for(;;){}
fail:airborne_result=0x5a;for(;;){}
}
