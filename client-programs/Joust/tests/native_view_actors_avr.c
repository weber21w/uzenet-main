#include <string.h>
#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust7800_consts.h"
volatile u8 view_actors_result,view_actors_error,view_actors_marker;
volatile u32 view_actors_case;
static u8 original[JOUST7800_RAM_SIZE],reference,stop_at,mutate_rotation;
static u8 calls[2],rooms[2];
struct Record {JoustViewSprite sprite;u8 frame_count;};
static struct Record trace[2][32];
static JoustViewFrame frame;
extern void JoustView_Pterries(JoustViewFrame *),JoustView_EggRiders(JoustViewFrame *);
extern void RefPterries(JoustViewFrame *),RefEggRiders(JoustViewFrame *);
static inline void clobber(void){
 __asm__ volatile("ldi r18,165\n\tmov r0,r18\n\tldi r19,61\n\tldi r20,237\n\tldi r21,116\n\tldi r22,31\n\tldi r23,186\n\tldi r24,205\n\tldi r25,53\n\tldi r26,218\n\tldi r27,72\n\tldi r30,242\n\tldi r31,24\n\t":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void sink(void *context,const JoustViewSprite *sprite){
 if(context!=(void *)0xbeef || calls[reference]>=32){view_actors_error=1;return;}
 struct Record *record=&trace[reference][calls[reference]++];
 record->sprite=*sprite;record->frame_count=frame.sprite_count;clobber();
}
static bool room(void *context){
 if(context!=(void *)0xbeef)view_actors_error=2;
 rooms[reference]++;bool value=!stop_at || rooms[reference]<stop_at;
 if(mutate_rotation)frame.actor_rotation+=71;
 clobber();return value;
}
static u8 run(u8 kind,u8 state,u8 seed,u8 rotation,u8 active,u8 count,u8 sink_on,u8 stop,u8 uniform){
 memset(ram,0xa6,JOUST7800_RAM_SIZE);
 for(u8 slot=0;slot<12;slot++){
  u8 obj=13+slot;
  W8Array(EggStateBase,slot,uniform || !slot?state:state+slot*29);
  W8Array(EggX,slot,seed+slot*37);W8Array(EggY,slot,seed*73+slot*19);
  W8Array(EggLevelAndType,slot,seed+slot*7);W8Array(ObjectWiggleAnimation,obj,seed+slot*11);
 }
 for(u8 slot=0;slot<3;slot++){
  u8 obj=10+slot;
  W8Array(GameObjectState,obj,uniform || !slot?state:state+slot*29);
  W8Array(GameObjectAnimationFrame,obj,seed+slot*31);
  W8Array(GameObjectXCoordHi,obj,seed+slot*47);W8Array(GameObjectYCoordHi,obj,seed*73+slot*23);
  static const u8 directions[]={0,1,255};W8Array(GameObjectDirection,obj,directions[(seed+slot)%3]);
 }
 memcpy(original,ram,sizeof original);memset(&frame,0,sizeof frame);
 frame.sprite_sink=sink_on?sink:0;frame.sink_context=(void *)0xbeef;
 frame.sprite_room=active?room:0;frame.players_first=seed%3;frame.actor_rotation=rotation;frame.sprite_count=count;
 JoustViewFrame before=frame,after;
 stop_at=stop;mutate_rotation=(stop&1) && (seed&8);
 memset(trace,0,sizeof trace);memset(calls,0,sizeof calls);memset(rooms,0,sizeof rooms);
 reference=0;view_actors_marker=1;
 if(kind)JoustView_EggRiders(&frame);else JoustView_Pterries(&frame);
 view_actors_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 if(zero){view_actors_error=3;return 0;}
 after=frame;
 if(memcmp(original,ram,sizeof original)){view_actors_error=4;return 0;}
 frame=before;reference=1;view_actors_marker=3;
 if(kind)RefEggRiders(&frame);else RefPterries(&frame);
 view_actors_marker=4;
 if(memcmp(&frame,&after,sizeof frame) || calls[0]!=calls[1] || rooms[0]!=rooms[1] || memcmp(trace[0],trace[1],sizeof trace[0])){view_actors_error=5;return 0;}
 if(memcmp(original,ram,sizeof original)){view_actors_error=6;return 0;}
 view_actors_case++;return !view_actors_error;
}
int main(void){
 for(u16 state=0;state<256;state++)for(u8 s=0;s<16;s++)for(u8 kind=0;kind<2;kind++){
  u8 seed=state+s*7;
  if(!run(kind,state,seed,seed,seed&1,0,1,seed%14,0))goto bad;
 }
 for(u16 rotation=0;rotation<256;rotation++)for(u8 stop=0;stop<14;stop++)for(u8 kind=0;kind<2;kind++)
  if(!run(kind,kind?EggState_RiderOnShell:PterryState_Normal,rotation,rotation,1,0,1,stop,1))goto bad;
 static const u8 counts[]={0,1,62,63,64,65,255};
 for(u8 seed=0;seed<64;seed++)for(u8 count=0;count<7;count++)for(u8 active=0;active<2;active++)for(u8 kind=0;kind<2;kind++)
  if(!run(kind,kind?EggState_RiderOnShell:PterryState_Normal,seed*7,seed*31,active,counts[count],seed&2,0,1))goto bad;
 view_actors_result=0xa5;for(;;){}
bad:view_actors_result=0x5a;for(;;){}
}
