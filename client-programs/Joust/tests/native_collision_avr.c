/* Full native collision path versus C, with real scoring and player death. */
#include <string.h>
#include <avr/io.h>
#define JOUST_C_GAMEPLAY_REFERENCE 1
#define GameObjCollisionDetection ReferenceDetection
#define ProcessBirdToBirdCollisionLoop ReferenceLoop
#define HandlePlayerAndBirdCollision ReferenceHandle
#define BirdsAtSameHeight ReferenceSameHeight
#define VerticalBirdBounce ReferenceVertical
#define BirdsHaveBounced ReferenceBounce
#define ConvertKilledBirdToEgg ReferenceConvert
#define AddScoreBcdByte ReferenceBcd
#define UpdatePlayerScoreAndBonus ReferenceScore
#define DeadPlayerChecks ReferenceDead
#define StartPlayerDeath ReferenceDeath
#define CheckPlayerEggCollision ReferencePickup
#define HandlePlayerVsPterry ReferencePterry
#include "../src/collision_score.c"
#include "../src/physics.c"
#undef HandlePlayerVsPterry
#undef CheckPlayerEggCollision
#undef StartPlayerDeath
#undef DeadPlayerChecks
#undef UpdatePlayerScoreAndBonus
#undef AddScoreBcdByte
#undef ConvertKilledBirdToEgg
#undef BirdsHaveBounced
#undef VerticalBirdBounce
#undef BirdsAtSameHeight
#undef HandlePlayerAndBirdCollision
#undef ProcessBirdToBirdCollisionLoop
#undef GameObjCollisionDetection
extern bool GameObjCollisionDetection(u8,u8);
extern void ProcessBirdToBirdCollisionLoop(u8);
extern void VerticalBirdBounce(u8,u8);
extern void HandlePlayerAndBirdCollision(u8,u8);
extern void BirdsAtSameHeight(u8,u8);
extern void BirdsHaveBounced(u8,u8);
extern void ConvertKilledBirdToEgg(u8);
extern void UpdatePlayerScoreAndBonus(u8);
extern void DeadPlayerChecks(u8);
extern void StartPlayerDeath(u8);
extern void CheckPlayerEggCollision(u8);
extern void HandlePlayerVsPterry(u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 collision_result;
volatile uint16_t collision_case,collision_difference;
volatile uint32_t collision_asm_cycles,collision_c_cycles;
static uint32_t events;
static u8 active_x,active_y;
static u8 callback_mutate;
static void event(u8 kind,u8 arg){
 events=events*109u+kind*29u+arg;events=events*109u+R8(Temp61);events=events*109u+R8(Temp62);
 events=events*109u+R8Array(GameObjectState,active_x);
 events=events*109u+R8Array(GameObjectState,active_y);
 events=events*109u+R8Array(GameObjectXCoordHi,active_x);
 events=events*109u+R8Array(GameObjectYCoordHi,active_y);
 events=events*109u+R8(EggsPresentCount);
 events=events*109u+R8(P0Lives);events=events*109u+R8(P1Lives);
 events=events*109u+R8(GameActiveFlag);events=events*109u+R8(Temp60);
 events=events*109u+R8(Temp5E);events=events*109u+R8(Temp5F);
 events=events*109u+R8Array(GameObjectXVelocity,active_x);
 events=events*109u+R8Array(GameObjectXVelocity,active_y);
 __asm__ __volatile__("ldi r22,0x77\n\tldi r26,0x55\n\tldi r27,0xaa\n\tldi r30,0x33\n\tldi r31,0xcc":::"r22","r26","r27","r30","r31");
}
void ScheduleSFX(u8 v){event(1,v);}
void SilenceSFXIfPlaying(u8 v){event(2,v);}
void UpdateScoreDisplay(void){event(3,0);}
void UpdatePlayerLivesDisplayed(void){event(4,0);}
void DisplayGameMessage(u8 v){event(5,v);}
void CreateScorePopupAtObjectLocation(void){
 event(6,R8(Temp60));
#ifdef COLLISION_PICKUP_TEST
 if(callback_mutate)W8Array(P0EggPointLevel,active_x,(u8)(R8Array(P0EggPointLevel,active_x)+1));
#endif
}
void SetupNextLevel(void){
 event(7,R8(Level));
 W8(Level,(u8)(R8(Level)+1));
 if(callback_mutate){
  W8Array(GameObjectDirection,active_y,R8Array(GameObjectDirection,active_y)^1);
  W8Array(GameObjectYCoordHi,active_y,(u8)(R8Array(GameObjectYCoordHi,active_y)+1));
 }
}
static uint16_t seed=9271;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static const u8 states[8] PROGMEM={State_Dead,State_Born1,State_Invincible,State_Born2,State_Normal,State_Hit,State_TrollHasBird,State_Normal};
int main(void){
 TCCR1B=1;
 for(collision_case=0;collision_case<8192;collision_case++){
  uint16_t pass=collision_case;
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 x=pass%25,y=(pass/25)%25;
  callback_mutate=(pass>>7)&1;
#if defined(COLLISION_PICKUP_TEST) || defined(COLLISION_PTERRY_TEST)
  x=pass&1;
  W8(P0Lives,3);W8(P1Lives,3);W8(DemoMode,(pass>>8)&1);
  W8Array(GameObjectState,x,State_Normal);W8Array(ObjectBirdLevelAndType,x,x);
  W8Array(P0EggPointLevel,x,pass);
 #ifdef COLLISION_PICKUP_TEST
  y=13+(pass/2)%12;
  for(u8 n=13;n<25;n++){W8Array(GameObjectState,n,EggState_None);W8Array(GameObjectHunterIndex,n,2+(pass+n)%9);}
  W8Array(GameObjectState,y,(pass>>5)%5);
  W8Array(GameObjectDirection,y,(pass&32)?0:1);
  W8Array(GameObjectInAir,x,(pass>>4)&1);
  W8(EggsPresentCount,(pass&4)?1:next());W8(EnemyBirdCount,(pass&8)?0:1);
  u8 probe=(pass/24)%8; s8 dx=0,dy=0;
  if(probe==1){dy=10;W8Array(GameObjectInAir,x,0);}
  if(probe>=2 && probe<=4){
   W8Array(GameObjectState,y,EggState_StandingRider);W8Array(GameObjectInAir,x,1);
   if(probe==2)dy=8;
   if(probe==3)dx=-8;
   if(probe==4){dx=-8;dy=-6;}
  }
  if(probe==5)dx=15;
  if(probe==6){dx=(s8)((pass>>3)%25)-12;dy=(s8)((pass>>7)%33)-16;}
  W8Array(GameObjectXCoordHi,y,(u8)(R8Array(GameObjectXCoordHi,x)+GetObjectCollisionOffsetX(x)-GetObjectCollisionOffsetX(y)+dx));
  W8Array(GameObjectYCoordHi,y,(u8)(R8Array(GameObjectYCoordHi,x)+GetObjectCollisionOffsetY(x)-GetObjectCollisionOffsetY(y)+dy));
  if(probe==7){
   u8 other=y==13?24:13;
   W8Array(GameObjectState,other,EggState_Egg);
   W8Array(GameObjectXCoordHi,other,R8Array(GameObjectXCoordHi,y));
   W8Array(GameObjectYCoordHi,other,R8Array(GameObjectYCoordHi,y));
  }
 #else
  y=10+(pass/2)%3;
  for(u8 n=10;n<13;n++)W8Array(GameObjectState,n,State_Dead);
  W8Array(GameObjectState,y,(pass&16)?PterryState_Normal:(pass&32)?PterryState_DefeatedVisual:State_Dead);
  W8Array(GameObjectYCoordHi,x,pass);
  W8Array(GameObjectXCoordHi,y,(u8)(R8Array(GameObjectXCoordHi,x)+GetObjectCollisionOffsetX(x)-GetObjectCollisionOffsetX(y)+(s8)((pass>>6)%31)-15));
  W8Array(GameObjectYCoordHi,y,(u8)(R8Array(GameObjectYCoordHi,x)+(s8)((pass>>4)%7)-2));
  W8Array(GameObjectDirection,x,next());
  W8Array(GameObjectDirection,y,(pass&64)?R8Array(GameObjectDirection,x):(u8)(R8Array(GameObjectDirection,x)^1));
  if((pass&7)==0){
   W8Array(GameObjectState,12,PterryState_Normal);
   W8Array(GameObjectXCoordHi,12,R8Array(GameObjectXCoordHi,y));
   W8Array(GameObjectYCoordHi,12,R8Array(GameObjectYCoordHi,y));
  }
 #endif
#elif defined(COLLISION_SCORE_TEST) || defined(COLLISION_DEAD_TEST) || defined(COLLISION_DEATH_TEST)
  x=pass&1;y=x^1;
  W8Array(P0Lives,x,pass);
  W8Array(P0Lives,y,(pass&2)?(u8)(pass-1):next());
  W8(DemoMode,(pass>>10)&1);W8(Temp61,pass>>5);W8(Temp62,pass);
  if((pass&7)==0)W8Array(P0Lives,x,127);
  if((pass&7)==1)W8Array(P0Lives,x,255);
  if((pass&7)==2)W8Array(P0Lives,x,0);
  if((pass&7)==3)W8Array(P0Lives,x,128);
  if((pass&7)==4)W8Array(P0Lives,x,1);
  W8Array(GameObjectState,x,(pass&8)?State_Dead:pgm_read_byte(states+((pass>>4)&7)));
  W8Array(ObjectBirdLevelAndType,x,next());
  W8(PterryCountdownHi,(pass&16)?0:next());
  for(u8 n=10;n<13;n++){
   W8Array(GameObjectState,n,(pass+n)%4==0?State_Dead:(pass+n)%4==1?PterryState_DefeatedVisual:PterryState_Normal);
   W8Array(PterryDefeatedFlag,n,(pass+n)%3);
   W8Array(GameObjectDirection,n,(pass+n)&1?255:1);
  }
#elif defined(COLLISION_VERTICAL_TEST)
  x=pass%10;y=(pass/10)%10;
  W8Array(GameObjectYVelocityLo,x,pass);
  if(pass&1){W8Array(GameObjectYVelocityLo,y,(pass&2)?0:255);W8Array(GameObjectYVelocityHi,x,(pass>>2)%4);W8Array(GameObjectYVelocityHi,y,(pass&4)?0:255);}
#elif defined(COLLISION_LOOP_TEST) || defined(COLLISION_OUTCOME_TEST) || defined(COLLISION_BOUNCE_TEST) || defined(COLLISION_EGG_TEST)
 #ifdef COLLISION_LOOP_TEST
  x=pass%10;y=x?(pass/10)%x:0;
 #else
  x=pass%10;y=(pass/10)%10;
 #endif
 #ifdef COLLISION_EGG_TEST
  x=2+pass%8;
 #endif
  for(u8 n=0;n<10;n++){
   W8Array(GameObjectState,n,pgm_read_byte(states+((pass+n)&7)));
   W8Array(GameObjectAlive,n,((pass+n)&16)?0:1);
   W8Array(ObjectBirdLevelAndType,n,n%5);
  }
  if(pass&1){
   for(u8 n=0;n<10;n++){W8Array(GameObjectState,n,State_Normal);W8Array(GameObjectAlive,n,1);}
   W8Array(GameObjectXCoordHi,y,R8Array(GameObjectXCoordHi,x)+(s8)((pass>>4)%12)-6);
   W8Array(GameObjectYCoordHi,y,R8Array(GameObjectYCoordHi,x)+(s8)((pass>>7)%9)-4);
  }
  for(u8 n=13;n<25;n++)W8Array(GameObjectState,n,n==13+(pass>>3)%13?State_Dead:EggState_Egg);
  W8(P0Lives,3);W8(P1Lives,3);W8(DemoMode,(pass>>3)&1);
  W8(PlayerWasGladiator,(pass&64)?1:0);
 #ifdef COLLISION_BOUNCE_TEST
  W8(TempCollisionOverlap,(pass>>1)&15);
  W8Array(GameObjectXVelocity,x,pass);W8Array(GameObjectInAir,y,pass&2);
 #endif
#else
  if(pass&1){
   W8Array(GameObjectXCoordHi,y,(u8)(R8Array(GameObjectXCoordHi,x)+GetObjectCollisionOffsetX(x)-GetObjectCollisionOffsetX(y)+(s8)(pass/625)-4));
   W8Array(GameObjectYCoordHi,y,(u8)(R8Array(GameObjectYCoordHi,x)+GetObjectCollisionOffsetY(x)-GetObjectCollisionOffsetY(y)+(s8)((pass>>3)%32)-16));
  }
#endif
  active_x=x;active_y=y;
  memcpy(expected,ram,sizeof ram);events=0;Cpu_SetCarry(pass&1);
  uint16_t start=TCNT1;u8 actual=0;
#if defined(COLLISION_PICKUP_TEST)
  CheckPlayerEggCollision(x);
#elif defined(COLLISION_PTERRY_TEST)
  HandlePlayerVsPterry(x);
#elif defined(COLLISION_SCORE_TEST)
  UpdatePlayerScoreAndBonus(x);
#elif defined(COLLISION_DEAD_TEST)
  DeadPlayerChecks(x);
#elif defined(COLLISION_DEATH_TEST)
  StartPlayerDeath(x);
#elif defined(COLLISION_VERTICAL_TEST)
  VerticalBirdBounce(x,y);
#elif defined(COLLISION_LOOP_TEST)
  ProcessBirdToBirdCollisionLoop(x);
#elif defined(COLLISION_OUTCOME_TEST)
  HandlePlayerAndBirdCollision(x,y);
#elif defined(COLLISION_BOUNCE_TEST)
  BirdsHaveBounced(x,y);
#elif defined(COLLISION_EGG_TEST)
  ConvertKilledBirdToEgg(x);
#else
  actual=GameObjCollisionDetection(x,y);
#endif
  collision_asm_cycles+=(uint16_t)(TCNT1-start);uint32_t trace=events;u8 carry=Cpu_GetCarry();
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  events=0;Cpu_SetCarry(pass&1);start=TCNT1;u8 reference=0;
#if defined(COLLISION_PICKUP_TEST)
  ReferencePickup(x);
#elif defined(COLLISION_PTERRY_TEST)
  ReferencePterry(x);
#elif defined(COLLISION_SCORE_TEST)
  ReferenceScore(x);
#elif defined(COLLISION_DEAD_TEST)
  ReferenceDead(x);
#elif defined(COLLISION_DEATH_TEST)
  ReferenceDeath(x);
#elif defined(COLLISION_VERTICAL_TEST)
  ReferenceVertical(x,y);
#elif defined(COLLISION_LOOP_TEST)
  ReferenceLoop(x);
#elif defined(COLLISION_OUTCOME_TEST)
  ReferenceHandle(x,y);
#elif defined(COLLISION_BOUNCE_TEST)
  ReferenceBounce(x,y);
#elif defined(COLLISION_EGG_TEST)
  ReferenceConvert(x);
#else
  reference=ReferenceDetection(x,y);
#endif
  collision_c_cycles+=(uint16_t)(TCNT1-start);
  if(actual!=reference || trace!=events || carry!=Cpu_GetCarry()){collision_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){collision_difference=n;goto fail;}
 }
 collision_result=0xa5;for(;;){}
fail:collision_result=0x5a;for(;;){}
}
