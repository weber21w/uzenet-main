#include <string.h>
#include "joust7800_view.h"
#include "joust7800_ram.h"
volatile u8 view_effects_result,view_effects_error,view_effects_marker;
volatile u32 view_effects_case;
static u8 original[JOUST7800_RAM_SIZE],reference,stop_at;
static u8 calls[2],rooms[2];
struct Record {JoustViewSprite sprite;u8 frame_count;};
static struct Record trace[2][32];
static JoustViewFrame frame;
extern void JoustView_Effects(JoustViewFrame *),JoustView_Flames(JoustViewFrame *);
extern void RefEffects(JoustViewFrame *),RefFlames(JoustViewFrame *);
static inline void clobber(void){
 __asm__ volatile("ldi r18,165\n\tmov r0,r18\n\tldi r19,61\n\tldi r20,237\n\tldi r21,116\n\tldi r22,31\n\tldi r23,186\n\tldi r24,205\n\tldi r25,53\n\tldi r26,218\n\tldi r27,72\n\tldi r30,242\n\tldi r31,24\n\t":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void sink(void *context,const JoustViewSprite *sprite){
 if(context!=(void *)0xbeef || calls[reference]>=32){view_effects_error=1;return;}
 struct Record *record=&trace[reference][calls[reference]++];record->sprite=*sprite;
 record->frame_count=frame.sprite_count;clobber();
}
static bool room(void *context){
 if(context!=(void *)0xbeef)view_effects_error=2;
 rooms[reference]++;bool value=!stop_at || rooms[reference]<stop_at;clobber();return value;
}
static u8 run(u8 entry,u8 seed,u8 mode,u8 active,u8 count,u8 sink_on,u8 stop,u8 flame_x){
 memset(ram,0xa6,JOUST7800_RAM_SIZE);
 W8(BridgeBurningWidth,mode==1 || mode==3?30:mode==2?29:seed);
 W8(ESRoutineIndex+7,mode==1 || mode==3?1:mode==2?0:seed^128);
 for(u8 side=0;side<2;side++){
  u16 address=side?RightTopFlameGfxLo:LeftTopFlameGfxLo;
  W8(address,mode==1?0x20+(seed+side*13)%27:mode==2?0x1f:seed^(side?128:0));
  W8(address+3,mode==1?(side?249+seed%7:seed%160):mode==3?(side?(u8)(255-flame_x):flame_x):seed*73+side*17);
 }
 static const u16 sparkles[]={0x1fb2,0x1fc9,0x1fcd};
 for(u8 slot=0;slot<3;slot++){
  W8(sparkles[slot],mode==1?0xbe + (seed+slot)%6:mode==2?0xbd:seed+slot*17);
  W8(sparkles[slot]+3,mode==1?(seed+slot*31)%160:seed*73+slot*31);
 }
 for(u8 slot=0;slot<2;slot++){
  W8Array(P0DeathState,slot,mode==2?0:seed+slot*17);
  W8Array(PlayerExplosionXCoord,slot,seed+slot*47);W8Array(PlayerExplosionYCoord,slot,seed*73+slot*19);
 }
 for(u8 slot=0;slot<6;slot++){
  W8Array(PlatformDissolveAnimationFlag0,slot,mode==2?0:seed+slot*29);
  W8Array(PlatformDissolveAnimationXCoord0,slot,seed+slot*37);W8Array(PlatformDissolveAnimationYCoord0,slot,seed*73+slot*17);
 }
 W8(TrollState,mode==2?0:seed);W8(TrollGfxOffset,seed);W8(TrollXCoord,seed*31);W8(TrollYCoord,seed*73);
 W8(TrollTargetIndex,mode==1?1:seed);
 for(u8 slot=0;slot<12;slot++){
  W8Array(ScorePopup_ActiveTimerBase,slot,mode==2?0:seed+slot*7);
  W8Array(ScorePopup_CharDataLoBase,slot,seed+slot*4);
  W8Array(ScorePopup_XCoordBase,slot,seed+slot*13);W8Array(ScorePopup_ZoneIndexBase,slot,seed+slot*17);
 }
 memcpy(original,ram,sizeof original);memset(&frame,0,sizeof frame);
 frame.sprite_sink=sink_on?sink:0;frame.sink_context=(void *)0xbeef;frame.sprite_room=active?room:0;
 frame.players_first=seed%3;frame.actor_rotation=seed;frame.sprite_count=count;
 JoustViewFrame before=frame,after;
 stop_at=stop;memset(trace,0,sizeof trace);memset(calls,0,sizeof calls);memset(rooms,0,sizeof rooms);
 reference=0;view_effects_marker=1;
 if(entry)JoustView_Flames(&frame);else JoustView_Effects(&frame);
 view_effects_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){view_effects_error=3;return 0;}
 after=frame;
 if(memcmp(original,ram,sizeof original)){view_effects_error=4;return 0;}
 frame=before;reference=1;view_effects_marker=3;
 if(entry)RefFlames(&frame);else RefEffects(&frame);
 view_effects_marker=4;
 if(memcmp(&frame,&after,sizeof frame) || calls[0]!=calls[1] || rooms[0]!=rooms[1] || memcmp(trace[0],trace[1],sizeof trace[0])){view_effects_error=5;return 0;}
 if(memcmp(original,ram,sizeof original)){view_effects_error=6;return 0;}
 view_effects_case++;return !view_effects_error;
}
int main(void){
 for(u16 seed=0;seed<256;seed++)for(u8 variant=0;variant<8;variant++)for(u8 entry=0;entry<2;entry++)
  if(!run(entry,seed,variant%3,variant&1,0,1,seed%27,0))goto bad;
 for(u8 stop=0;stop<27;stop++)for(u8 seed=0;seed<64;seed++)for(u8 entry=0;entry<2;entry++)
  if(!run(entry,seed*7,1,1,0,1,stop,0))goto bad;
 static const u8 counts[]={0,1,62,63,64,65,255};
 for(u8 count=0;count<7;count++)for(u8 seed=0;seed<64;seed++)for(u8 active=0;active<2;active++)for(u8 entry=0;entry<2;entry++)
  if(!run(entry,seed*7,1,active,counts[count],seed&2,0,0))goto bad;
 static const u8 edges[]={0,1,7,8,151,152,159,160,161,247,248,249,250,253,254,255};
 for(u16 low=0;low<256;low++)for(u8 edge=0;edge<16;edge++)
  if(!run(1,low,3,1,0,1,0,edges[edge]))goto bad;
 view_effects_result=0xa5;for(;;){}
bad:view_effects_result=0x5a;for(;;){}
}
