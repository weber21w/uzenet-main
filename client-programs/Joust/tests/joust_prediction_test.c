/* Compare disposable motion to the existing confirmed C primitives.
 * Including game.c exposes its private ground animation without duplicating it. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "joust_prediction.h"
#include "joust_frontend.h"
#include "joust7800_ram.h"
#include "joust7800_consts.h"
#include "joust_uzebox_input.h"
#include "../src/game.c"
static u8 original[JOUST7800_RAM_SIZE];
u8 joust_frontend_mode,joust_title_option;
static u8 fixture_seat,fixture_steps=2;
static bool fixture_online=true;
bool JoustNet_Playing(void){return fixture_online;}
u8 JoustNet_Seat(void){return fixture_seat;}
u8 JoustNet_Preview(u8 live,u8 inputs[2]){(void)live;inputs[0]=6;inputs[1]=2;return fixture_steps;}
static unsigned seed=427;
static u8 random_byte(void){seed=seed*1103515245u+12345u;return seed>>16;}
static u8 raw(u8 packed){return ((packed&1)?JOUST_UZEBOX_BTN_LEFT:0)|
 ((packed&2)?JOUST_UZEBOX_BTN_RIGHT:0)|((packed&4)?JOUST_UZEBOX_BTN_A:0);}
static void queues(void){
 for(unsigned bits=0;bits<256;bits++){
  u16 q=JoustPreview_Reset();
  q=JoustPreview_Append(q,bits);assert(JoustPreview_Count(q)==1);
  assert((q&15)==JoustPreview_Pack(bits));
  q=JoustPreview_Retire(q,0);assert(JoustPreview_Prefix(q)==1 && JoustPreview_Count(q)==1);
  q=JoustPreview_Append(q,bits^255);q=JoustPreview_Retire(q,0);
  assert(!JoustPreview_Prefix(q) && JoustPreview_Count(q)==2);
  q=JoustPreview_Append(q,bits);assert(JoustPreview_Count(q)==3);
  q=JoustPreview_Retire(q,bits);assert(JoustPreview_Count(q)==2 && !JoustPreview_Prefix(q));
  assert((q&15)==JoustPreview_Pack(bits^255));
  q=JoustPreview_Retire(q,bits^255);q=JoustPreview_Retire(q,bits);
  assert(!JoustPreview_Count(q) && !JoustPreview_Prefix(q));
  assert(JoustPreview_Prefix(JoustPreview_Retire(q,bits))==3);
  q=JoustPreview_Append(0,bits);q=JoustPreview_Retire(q,bits^0x04);
  assert(JoustPreview_Prefix(q)==3);
  q=JoustPreview_Append(0,bits);q=JoustPreview_Append(q,bits);q=JoustPreview_Append(q,bits);
  assert(JoustPreview_Prefix(JoustPreview_Append(q,bits))==3);
 }
}
static void guards(void){
 memset(ram,0,sizeof ram);joust_frontend_mode=JGAME;
 RP(BirdPhysicsIndexMinByType)[3]=10;
 for(u8 slot=0;slot<2;slot++){
  RP(GameObjectState)[slot]=State_Normal;RP(GameObjectAlive)[slot]=1;
  RP(ObjectBirdLevelAndType)[slot]=3;RP(P0Lives)[slot]=4;
  RP(GameObjectXCoordHi)[slot]=0x90;RP(GameObjectYCoordHi)[slot]=0x20;
  RP(GameObjectInAir)[slot]=1;RP(GameObjectDirection)[slot]=1;
  RP(P0LastFire)[slot]=RP(P0CurrentFire)[slot]=RP(P0FireDebounce)[slot]=128;
 }
 for(fixture_seat=0;fixture_seat<2;fixture_seat++){
  JoustPreviewPose pose;memcpy(original,ram,sizeof ram);u8 carry=Cpu_GetCarry();
  JoustPreview_Build(&pose);assert(pose.slot==fixture_seat && pose.y<0x20);
  assert(!memcmp(original,ram,sizeof ram) && Cpu_GetCarry()==carry);
  for(u8 mode=0;mode<=JENTRY;mode++)if(mode!=JGAME){
   joust_frontend_mode=mode;JoustPreview_Build(&pose);assert(pose.slot==255);
  }
  joust_frontend_mode=JGAME;
  const u8 states[]={State_Dead,State_Born1,State_Born2,State_Invincible,State_Hit,State_TrollHasBird};
  for(u8 i=0;i<sizeof states;i++){
   RP(GameObjectState)[fixture_seat]=states[i];JoustPreview_Build(&pose);assert(pose.slot==255);
  }
  RP(GameObjectState)[fixture_seat]=State_Normal;
  RP(P0Lives)[fixture_seat]=255;JoustPreview_Build(&pose);assert(pose.slot==255);RP(P0Lives)[fixture_seat]=4;
  RP(GameObjectAlive)[fixture_seat]=0;JoustPreview_Build(&pose);assert(pose.slot==255);RP(GameObjectAlive)[fixture_seat]=1;
  RP(ObjectBirdLevelAndType)[fixture_seat]=1;JoustPreview_Build(&pose);assert(pose.slot==255);RP(ObjectBirdLevelAndType)[fixture_seat]=3;
  W8(GameActiveFlag,1);JoustPreview_Build(&pose);assert(pose.slot==255);W8(GameActiveFlag,0);
  W8(DemoMode,1);JoustPreview_Build(&pose);assert(pose.slot==255);W8(DemoMode,0);
  fixture_online=false;JoustPreview_Build(&pose);assert(pose.slot==255);fixture_online=true;
  fixture_steps=0;JoustPreview_Build(&pose);assert(pose.slot==255);fixture_steps=2;
 }
 puts("Prediction guards: both owned seats, pause/lobby/demo, death, respawn, protection, troll, lives and unavailable history passed");
}
int main(void){
 queues();unsigned accepted=0,rejected=0;
 for(unsigned pass=0;pass<32768;pass++){
  memset(ram,0,sizeof ram);u8 slot=pass&1,pad=(pass>>1)&7;
  W8(PlatformPresentBitmask,random_byte()&127);W8(BridgeBurningWidth,random_byte()&63);
  RP(BirdPhysicsIndexMinByType)[3]=10;RP(BirdPhysicsIndexMaxByType)[3]=0;
  RP(ObjectBirdLevelAndType)[slot]=3;RP(GameObjectState)[slot]=State_Normal;
  RP(GameObjectAlive)[slot]=1;RP(P0Lives)[slot]=3;
  RP(GameObjectXCoordHi)[slot]=0x1a+random_byte()%165;
  RP(GameObjectYCoordHi)[slot]=16+random_byte()%160;
  RP(GameObjectXCoordLo)[slot]=random_byte();RP(GameObjectYCoordLo)[slot]=random_byte();
  RP(GameObjectXVelocity)[slot]=(u8)(random_byte()%11-5);
  RP(GameObjectYVelocityHi)[slot]=(u8)(random_byte()%9-4);RP(GameObjectYVelocityLo)[slot]=random_byte();
  RP(GameObjectDirection)[slot]=random_byte()&1?1:255;RP(GameObjectInAir)[slot]=random_byte()&1;
  RP(P0FireDebounce)[slot]=(random_byte()&1)*128;
  RP(P0LastFire)[slot]=(random_byte()&1)*128;RP(P0CurrentFire)[slot]=(random_byte()&1)*128;
  RP(P0JoyDelay)[slot]=random_byte()%5;RP(GameObjectSkidDirection)[slot]=random_byte()%3==0?0:RP(GameObjectDirection)[slot];
  RP(GameObjectChargingTimer)[slot]=random_byte()%5;
  RP(GameObjectFootstepAnimTimer)[slot]=random_byte()%5;RP(GameObjectFootstepAnimIndex)[slot]=random_byte()%5;
  RP(GameObjectAnimationFrame)[slot]=random_byte()%3;RP(GameObjectPlatformSkipState)[slot]=random_byte()&1;
  W8(SFXChannel0Index,255);W8(SFXChannel1Index,255);
  JoustPreviewMotion actual,expected;JoustPreview_Load(&actual,slot);
  for(u8 step=0;step<2;step++,pad^=4){
  memcpy(original,ram,sizeof ram);u8 carry=Cpu_GetCarry();
  bool safe=JoustPreview_Step(&actual,pad,slot);
  assert(!memcmp(original,ram,sizeof ram) && carry==Cpu_GetCarry());
  if(!safe){rejected++;break;}
  UzeboxRawInput pads={0,0};if(slot)pads.p1_buttons=raw(pad);else pads.p0_buttons=raw(pad);
  InputState mapped=UzeboxInput_MapRawTo7800(&pads);Platform_SetInput(&mapped);
  NmiProcessNormalGame();ProcessPlayerInput(slot);ProcessBirdPlatformInteraction(slot);UpdateAirborneObjectPhysics(slot);
  if(!RP(GameObjectInAir)[slot]){
   if(RP(GameObjectSkidDirection)[slot])ProcessSkidDeceleration(slot);
   else if(RP(GameObjectXVelocity)[slot])ProcessFootstepAnimation(slot);
   else RP(GameObjectFootstepAnimIndex)[slot]=0;
  }
  NmiProcessNormalGame();JoustPreview_Load(&expected,slot);
  if(memcmp(&actual,&expected,sizeof actual)){
   fprintf(stderr,"Motion mismatch pass=%u slot=%u input=%u\n",pass,slot,pad);
   for(unsigned n=0;n<sizeof actual;n++)if(((u8 *)&actual)[n]!=((u8 *)&expected)[n])
    fprintf(stderr," byte %u preview=%u confirmed=%u\n",n,((u8 *)&actual)[n],((u8 *)&expected)[n]);
   return 1;
  }
  accepted++;
  }
 }
 assert(accepted>60000);
 printf("Prediction: 256 queue cases, %u exact motion cases, %u conservative fallbacks; full RAM/carry unchanged\n",accepted,rejected);
 guards();return 0;
}
