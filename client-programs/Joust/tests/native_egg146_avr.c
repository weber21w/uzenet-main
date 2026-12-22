/* Run production AVR and retained C on identical complete packed RAM states. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define RunGroundedEggObjectProcessing ReferenceEgg
#define RunEggObjectProcessing ReferenceEggAll
#include "../src/egg.c"
#undef RunGroundedEggObjectProcessing
#undef RunEggObjectProcessing
extern void RunGroundedEggObjectProcessing(u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 egg_asm_result;
volatile uint16_t egg_case;
volatile uint32_t egg_asm_cycles,egg_c_cycles;
static u8 sound,calls;
void ScheduleSFX(u8 value){sound=value;calls++;}
static uint16_t seed=37;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static const u8 highs[8] PROGMEM={0,1,7,8,127,128,129,255};
static const u8 lows[4] PROGMEM={0,1,2,255};
int main(void){
 TCCR1B=1;
 for(egg_case=0;egg_case<8192;egg_case++){
  uint16_t pass=egg_case;
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 slot=10+pass%15;
  W8Array(GameObjectState,slot,1+(pass&3));
  W8Array(GameObjectCountdownLo,slot,pgm_read_byte(lows+((pass>>2)&3)));
  W8Array(GameObjectCountdownHi,slot,pgm_read_byte(highs+((pass>>4)&7)));
  W8(Difficulty,(pass>>7)&3);
  W8(EnemyBirdCount,(pass>>9)&7);W8(MaxEnemyBirdCount,4);
  if(pass&4096){
   u8 platform=(pass>>4)%7,edge=(pass>>7)&3;
   u8 left=JOUST_READ_BYTE(PlatformLeftsideCoordinate,platform);
   u8 right=JOUST_READ_BYTE(PlatformRightsideCoordinate,platform);
   W8Array(GameObjectYCoordHi,slot,JOUST_READ_BYTE(PlatformTopCoordinate,platform));
   W8Array(GameObjectXCoordHi,slot,edge==0?(u8)(left-1):edge==1?left:edge==2?(u8)(right-1):right);
  }
  for(u8 n=2;n<10;n++)W8Array(GameObjectState,n,State_Normal);
  W8Array(GameObjectState,2+(pass%8),State_Dead);
  memcpy(expected,ram,sizeof ram);calls=sound=0;
  uint16_t start=TCNT1;RunGroundedEggObjectProcessing(slot);
  egg_asm_cycles+=(uint16_t)(TCNT1-start);u8 ac=calls,as=sound;
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  calls=sound=0;start=TCNT1;ReferenceEgg(slot);
  egg_c_cycles+=(uint16_t)(TCNT1-start);
  if(ac!=calls || as!=sound || memcmp(ram,expected,sizeof ram))goto fail;
 }
 egg_asm_result=0xa5;for(;;){}
fail:egg_asm_result=0x5a;for(;;){}
}
