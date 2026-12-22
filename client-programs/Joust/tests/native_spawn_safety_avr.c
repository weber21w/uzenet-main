/* Retained complete C is compiled independently of the standalone ASM. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define GetSpawnSearchStartPlatform ReferenceStart
#define GetNextSpawnSearchPlatform ReferenceNext
#define SpawnObjectStateIsIgnored ReferenceIgnored
#define IsSpawnPlatformAvailable ReferenceAvailable
#define ObjectBlocksSpawnPlatform ReferenceBlocks
#define SpawnPointSafetyCheck ReferenceSearch
#include "../src/game.c"
#undef GetSpawnSearchStartPlatform
#undef GetNextSpawnSearchPlatform
#undef SpawnObjectStateIsIgnored
#undef IsSpawnPlatformAvailable
#undef ObjectBlocksSpawnPlatform
#undef SpawnPointSafetyCheck
extern u8 GetSpawnSearchStartPlatform(u8);
extern u8 GetNextSpawnSearchPlatform(u8,u8);
extern bool SpawnObjectStateIsIgnored(u8);
extern bool IsSpawnPlatformAvailable(u8);
extern bool ObjectBlocksSpawnPlatform(u8,u8);
extern void SpawnPointSafetyCheck(u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result,enemy_marker;
volatile uint16_t enemy_case,enemy_difference;
static u8 operation;
static uint16_t seed=9271;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static u8 run(u8 ref,u8 slot,u8 platform){
#if defined(ENEMY_SEARCH_TEST)
 if(ref)ReferenceSearch(slot);else SpawnPointSafetyCheck(slot);return 0;
#elif defined(ENEMY_HELPERS_TEST)
 if(operation==0)return ref?ReferenceStart(slot):GetSpawnSearchStartPlatform(slot);
 if(operation==1)return ref?ReferenceNext(slot,platform):GetNextSpawnSearchPlatform(slot,platform);
 if(operation==2)return ref?ReferenceIgnored(slot):SpawnObjectStateIsIgnored(slot);
 return ref?ReferenceAvailable(platform):IsSpawnPlatformAvailable(platform);
#else
 return ref?ReferenceBlocks(slot,platform):ObjectBlocksSpawnPlatform(slot,platform);
#endif
}
int main(void){
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;
  u8 slot=pass%10,platform=(pass>>8)&3;
#if defined(ENEMY_DISTANCE_TEST)
  W8Array(GameObjectState,slot,1);
  W8Array(GameObjectXCoordHi,slot,(u8)(JOUST_READ_BYTE(PlayerRespawnX,platform)+(u8)pass));
  W8Array(GameObjectYCoordHi,slot,(u8)(JOUST_READ_BYTE(PlayerRespawnY,platform)+(pass>>8)));
#elif defined(ENEMY_STATES_TEST)
  slot=(pass>>8)%10;platform=(pass>>8)/10;
  W8Array(GameObjectState,slot,pass);
  W8Array(GameObjectSpawnPlatformIndex,slot,platform);
  W8Array(GameObjectXCoordHi,slot,JOUST_READ_BYTE(PlayerRespawnX,platform));
  W8Array(GameObjectYCoordHi,slot,JOUST_READ_BYTE(PlayerRespawnY,platform));
#elif defined(ENEMY_SEARCH_TEST)
  slot=(pass>>5)&15;
  u8 scene=(pass>>9)&15;
  for(u8 n=0;n<4;n++){
   W8Array(SpawnPlatformDissolved0,n,(pass>>n)&1);
   W8Array(TempSpawnUnsafeCounter,n,(u8)(pass+n));
  }
  for(u8 n=0;n<10;n++){
   if(scene<8)W8Array(GameObjectState,n,0);
   if(scene>=4 && scene<12){
    W8Array(GameObjectState,n,scene<8?6:1);
    u8 p=n&3;
    W8Array(GameObjectSpawnPlatformIndex,n,p);
    W8Array(GameObjectXCoordHi,n,(u8)(JOUST_READ_BYTE(PlayerRespawnX,p)+(pass&63)));
    W8Array(GameObjectYCoordHi,n,JOUST_READ_BYTE(PlayerRespawnY,p));
   }
  }
#elif defined(ENEMY_BOUNDS_TEST)
  slot=pass;platform=pass>>4;
#else
  operation=pass>>10;slot=operation==1?(pass&3):(u8)pass;platform=(pass>>2)&255;
#endif
  u8 carry=(pass>>7)&1;
  memcpy(expected,ram,sizeof ram);Cpu_SetCarry(carry);
  enemy_marker=1;u8 actual=run(0,slot,platform);enemy_marker=2;
  u8 final_carry=Cpu_GetCarry();
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  Cpu_SetCarry(carry);enemy_marker=3;u8 reference=run(1,slot,platform);enemy_marker=4;
  if(actual!=reference || final_carry!=Cpu_GetCarry()){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
