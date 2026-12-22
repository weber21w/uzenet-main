/* Full C oracle with independent RNG and callback-visible write trace. */
#include <string.h>
#include <avr/io.h>
#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_config.h"
#include "joust7800_consts.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"
u8 CpuCarryFlag;
u8 SpawnTestRandom(u8 carry);
#include "init_reference.h"
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result,enemy_marker;
volatile uint16_t enemy_case,enemy_difference;
static uint16_t seed=9271;
static u8 slot,type,level,difficulty,reference,mutate,trace[40],expected_trace[40],values[7],expected_values[7];
static const u16 fields[] JOUST_FLASH={GameObjectDirection,GameObjectChargingTimer,GameObjectFootstepAnimTimer,GameObjectFootstepAnimIndex,GameObjectYVelocityLo,GameObjectYVelocityHi,GameObjectYCoordLo,GameObjectXCoordLo,GameObjectXVelocity,GameObjectInAir,GameObjectPlatformSkipState,GameObjectSkidDirection,GameObjectXCoordHi,GameObjectYCoordHi,GameObjectAITargetDelayTimer,GameObjectAnimationFrame,ObjectBirdLevelAndType,GameObjectAIMode,GameObjectAlive,GameObjectTimerResetValue,GameObjectEventTimer1,GameObjectState,GameObjectCountdownLo,GameObjectTurnTimerIndex,GameObjectTurnCheckTimerLo,GameObjectTurnCheckTimerHi,GameObjectAITimerLo,GameObjectAITimerHi};
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
u8 SpawnTestRandom(u8 carry){
#if defined(ENEMY_FAST_TEST)
 /* Shared existing ASM RNG isolates the new initialization work. */
 return ReturnRandInAWithCarry(carry);
#else
 trace[0]=carry;
 for(u8 n=0;n<sizeof(fields)/sizeof(fields[0]);n++)trace[n+1]=R8(pgm_read_word(fields+n)+slot);
 trace[35]=R8(Temp66);trace[36]=R8(TempCollisionOverlap);trace[37]=R8(Level);trace[38]=R8(Difficulty);trace[39]=CpuCarryFlag;
 u8 result=reference?ReferenceRandomCarry(carry):ReturnRandInAWithCarry(carry);
 if(mutate){
  W8(Level,R8(Level)^0x43);W8(Difficulty,R8(Difficulty)^0xf3);
  W8Array(GameObjectTurnTimerIndex,slot,255);W8(Temp66,R8(Temp66)^0x8e);
  W8Array(ObjectBirdLevelAndType,slot,255);CpuCarryFlag^=1;
 }
 asm volatile("ldi r18,91\nldi r19,92\nldi r20,93\nldi r21,94\nldi r22,95\nldi r23,96\nldi r24,97\nldi r25,98\nldi r26,99\nldi r27,100\nldi r30,101\nldi r31,102" ::: "r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31");
 return result;
#endif
}
static void run(void){
#if defined(ENEMY_SPAWN_TEST) || defined(ENEMY_FAST_TEST)
 if(reference)ReferenceSpawnNewBird(slot);else SpawnNewBird(slot);
#else
 values[0]=reference?ReferenceGetBirdSpawnProgressionValue(level,difficulty):GetBirdSpawnProgressionValue(level,difficulty);
 values[1]=reference?ReferenceGetBirdSpawnTurnTimerBucket(level,difficulty):GetBirdSpawnTurnTimerBucket(level,difficulty);
 values[2]=reference?ReferenceGetBirdSpawnTurnTimerIndex(type,level,difficulty):GetBirdSpawnTurnTimerIndex(type,level,difficulty);
 values[3]=reference?ReferenceGetBirdSpawnAITimerBucket(level,difficulty):GetBirdSpawnAITimerBucket(level,difficulty);
 values[4]=reference?ReferenceGetBirdSpawnAITimerLo(level,difficulty):GetBirdSpawnAITimerLo(level,difficulty);
 values[5]=reference?ReferenceGetBirdSpawnAITimerHi(level,difficulty):GetBirdSpawnAITimerHi(level,difficulty);
 values[6]=reference?ReferenceGetBirdSpawnAIMode(type,level,difficulty):GetBirdSpawnAIMode(type,level,difficulty);
#endif
}
int main(void){
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  uint16_t pass=enemy_case+ENEMY_CASE_START;
  slot=pass%10;level=pass;difficulty=pass>>8;type=pass%5;mutate=(pass>>8)&1;
#if defined(ENEMY_MODE_TEST)
  type=(pass>>10)&3;if(type==3)type=255;difficulty=(pass>>8)&3;
#elif defined(ENEMY_SPAWN_TEST) || defined(ENEMY_FAST_TEST)
  difficulty=(pass>>9)&3;
  if(pass>=8192){type=next();level=next();difficulty=next();mutate=pass&1;}
#endif
  W8Array(ObjectBirdLevelAndType,slot,type);W8(Level,level);W8(Difficulty,difficulty);W8(IncrementingRandSeed,pass);
  u8 carry=(pass>>7)&1;CpuCarryFlag=carry;
  memcpy(expected,ram,sizeof ram);memset(trace,0,sizeof trace);memset(values,0,sizeof values);reference=0;
  enemy_marker=1;run();enemy_marker=2;
  u8 actual_carry=CpuCarryFlag;memcpy(expected_trace,trace,sizeof trace);memcpy(expected_values,values,sizeof values);
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  CpuCarryFlag=carry;memset(trace,0,sizeof trace);memset(values,0,sizeof values);reference=1;
  enemy_marker=3;run();enemy_marker=4;
  if(actual_carry!=CpuCarryFlag||memcmp(values,expected_values,sizeof values)||memcmp(trace,expected_trace,sizeof trace)){enemy_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
