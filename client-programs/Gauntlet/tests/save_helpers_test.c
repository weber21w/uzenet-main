#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "../nes-cache.h"
typedef uint8_t u8;typedef uint16_t u16;
u8 player_effects[4],player_repellent,player_repellent_time,s240_cache[640];
u8 player_class,player_rank;
extern u8 GameBit(u8 n);
u16 game_frame;
#define NesRead(a) s240_cache[NES_CACHE_ZERO+(a)-0x90]
#define NesWrite(a,v) (NesRead(a)=(v))
#define GAUNTLET_C_REFERENCE 1
#define EffectPickup EffectReference
#include "../effects.inc"
#undef EffectPickup
#define HeroHealth HeroHealthReference
#define GAUNTLET_DEFINE_HEALTH_TABLE
#include "../characters.h"
#undef HeroHealth
extern u8 EffectPickup(u8);
extern u16 HeroHealth(u8,u8),HealthLimit(void);
volatile u8 passed;volatile u16 failure,cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
int main(void){
 for(u16 n=0;n<8192;n++){
  u8 before[7],after[7];
  for(u8 i=0;i<7;i++)before[i]=(n*37+i*113)^(n>>4);
  memcpy(player_effects,before,4);player_repellent=before[4];player_repellent_time=before[5];NesRead(0xc5)=before[6];
  u8 want=EffectReference(n&255);
  memcpy(after,player_effects,4);after[4]=player_repellent;after[5]=player_repellent_time;after[6]=NesRead(0xc5);
  memcpy(player_effects,before,4);player_repellent=before[4];player_repellent_time=before[5];NesRead(0xc5)=before[6];
  CHECK(EffectPickup(n&255)==want);CHECK(!memcmp(after,player_effects,4));CHECK(after[4]==player_repellent&&after[5]==player_repellent_time&&after[6]==NesRead(0xc5));cases++;
 }
 for(u8 hero=0;hero<4;hero++)for(u16 rank=0;rank<256;rank++){
  CHECK(HeroHealth(hero,rank)==HeroHealthReference(hero,rank));
  player_class=hero;player_rank=rank;CHECK(HealthLimit()==HeroHealthReference(hero,rank>8?8:rank));cases++;
 }
 passed=1;test_done();for(;;);
}
