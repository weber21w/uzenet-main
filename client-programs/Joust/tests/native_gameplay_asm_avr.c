/* Execute original C and production assembly on identical packed snapshots. */
#include <string.h>
#include <avr/io.h>
#include "../uzebox/joust_uzebox_assets.h"
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define ApplyBirdFlapPhysics ReferenceFlap
#include "../src/game.c"
#undef ApplyBirdFlapPhysics
extern bool ApplyBirdFlapPhysics(u8);
#define FindBestTargetForGameObject ReferenceTarget
#include "../src/enemy_ai.c"
#undef FindBestTargetForGameObject
extern void FindBestTargetForGameObject(u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
static u8 sound,calls;
volatile u8 gameplay_asm_result;
volatile uint32_t flap_asm_cycles,flap_c_cycles,target_asm_cycles,target_c_cycles;
void ScheduleSFX(u8 value){sound=value;calls++;}
static uint16_t random=37;
static u8 next(void){random=random*109u+89u;return random>>8;}
static const u8 descriptors[][5] PROGMEM={
 {0x10,0x20,1,0x20,4},{0x11,0x28,1,0x40,4},
 {0x12,0x40,2,0x20,1},{0x13,0x40,2,0x28,1},
 {0x20,0x30,1,0x60,4},{0x21,0x38,1,0x60,4},{0x22,0x40,1,0x60,4},{0x23,0x40,2,0x30,1},
 {0x30,0x50,2,0x40,1},{0x31,0x52,2,0x44,1},{0x32,0x48,2,0x50,1},
 {0x40,0x60,3,0x20,4},{0x50,0x70,3,0x50,4},{0x60,0x80,3,0x60,1},
 {0x70,0x90,3,0x64,2},{0x80,0xa0,4,0x20,2},
 {0x90,JOUST_VIEW_SPRITE_FLAME_BASE,4,1,2},{0x91,0xc0,2,0x58,1},
 {0x92,0xd1,4,44,1},{0x93,0xd0,2,0x42,1}
};
int main(void){
 TCCR1B=1;
 for(uint16_t id=0;id<256;id++){
  uint32_t expected=0;
  for(u8 n=0;n<20;n++)if(pgm_read_byte(&descriptors[n][0])==id)
   for(u8 b=0;b<4;b++)expected|=(uint32_t)pgm_read_byte(&descriptors[n][b+1])<<(b*8);
  if(JoustUzebox_SpriteDescriptor(id)!=expected)goto fail;
 }
 for(uint16_t a=0;a<256;a++)for(uint16_t b=0;b<256;b++)for(u8 carry=0;carry<2;carry++){
  uint16_t lo=(a&15)+(b&15)+carry;
  if(lo>9)lo+=6;
  uint16_t total=(a&240)+(b&240)+lo;u8 overflow=total>153;
  if(overflow)total+=96;
  u8 out=99;
  if(AddScoreBcdByte(a,b,carry,&out)!=(u8)total || out!=overflow)goto fail;
 }
 for(uint16_t pass=0;pass<16384;pass++){
  u8 a=next(),b=next(),weight=next(),fall=next(),rise=next();
  uint16_t sum=a+weight;u8 lo=sum,hi=b+(sum>>8);
  if(!(hi&128)){if(hi>fall){hi=fall;lo=0;}}
  else if(hi<rise){hi=rise;lo=0;}
  if(ApplyGravityAndClampYVelocity(a,b,weight,fall,rise)!=((uint16_t)hi<<8|lo))goto fail;
 }
 for(uint16_t pass=0;pass<2048;pass++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 slot=pass%25;
  W8Array(ObjectBirdLevelAndType,slot,pass%5);
  W8Array(GameObjectState,slot,(pass&3)?State_Normal:State_TrollHasBird);
  W8Array(GameObjectInAir,slot,pass&1);
  memcpy(expected,ram,sizeof ram);calls=0;sound=0;
  uint16_t start=TCNT1;
  bool a=ApplyBirdFlapPhysics(slot);
  flap_asm_cycles+=(uint16_t)(TCNT1-start);u8 ac=calls,as=sound;
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  calls=0;sound=0;start=TCNT1;bool b=ReferenceFlap(slot);
  flap_c_cycles+=(uint16_t)(TCNT1-start);
  if(a!=b || ac!=calls || as!=sound || memcmp(ram,expected,sizeof ram))goto fail;
 }
 for(uint16_t pass=0;pass<2048;pass++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  /* Include all-invalid scans, all-valid scans, equal distances and wrap. */
  for(u8 slot=0;slot<25;slot++){
   W8Array(GameObjectState,slot,pass%4==0?0:pass%4==1?4:next()%24);
   if(pass%8==1){W8Array(GameObjectXCoordHi,slot,128);W8Array(GameObjectYCoordHi,slot,128);}
  }
  u8 slot=pass%10;
  memcpy(expected,ram,sizeof ram);uint16_t start=TCNT1;FindBestTargetForGameObject(slot);
  target_asm_cycles+=(uint16_t)(TCNT1-start);
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  start=TCNT1;ReferenceTarget(slot);
  target_c_cycles+=(uint16_t)(TCNT1-start);
  if(memcmp(ram,expected,sizeof ram))goto fail;
 }
 gameplay_asm_result=0xa5;for(;;){}
fail:gameplay_asm_result=0x5a;for(;;){}
}
