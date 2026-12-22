#include <string.h>
#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust7800_consts.h"
volatile u8 view_birds_result,view_birds_error,view_birds_marker;
volatile u32 view_birds_case;
static u8 original[JOUST7800_RAM_SIZE],reference,stop_at,protect_both;
static u8 calls[2],rooms[2];
struct Record {JoustViewSprite sprite;u8 frame_count;};
static struct Record trace[2][32];
static JoustViewFrame frame;
extern void JoustView_BirdRange(JoustViewFrame *,u8,u8),RefBirdRange(JoustViewFrame *,u8,u8);
static inline void clobber(void){
 __asm__ volatile("ldi r18,165\n\tmov r0,r18\n\tldi r19,61\n\tldi r20,237\n\tldi r21,116\n\tldi r22,31\n\tldi r23,186\n\tldi r24,205\n\tldi r25,53\n\tldi r26,218\n\tldi r27,72\n\tldi r30,242\n\tldi r31,24\n\t":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void sink(void *context,const JoustViewSprite *sprite){
 if(context!=(void *)0xbeef || calls[reference]>=32){view_birds_error=1;return;}
 struct Record *record=&trace[reference][calls[reference]++];
 record->sprite=*sprite;record->frame_count=frame.sprite_count;clobber();
}
static bool room(void *context){
 if(context!=(void *)0xbeef)view_birds_error=2;
 rooms[reference]++;bool value=!stop_at || rooms[reference]<stop_at;clobber();return value;
}
static u8 run(u8 state,u8 seed,u8 begin,u8 end,u8 order,u8 rotation,u8 room_on,u8 count,u8 sink_on){
 memset(ram,0xa6,JOUST7800_RAM_SIZE);
 for(u8 obj=0;obj<10;obj++){
  W8Array(GameObjectState,obj,obj==0?state:state+(obj*29));
  W8Array(GameObjectAlive,obj,(seed+obj)&1);
  W8Array(GameObjectInAir,obj,((seed>>1)+obj)&1);
  static const u8 directions[]={0,1,255,255};
  W8Array(GameObjectDirection,obj,directions[(seed+obj)%4]);
  W8Array(GameObjectXCoordHi,obj,seed+obj*37);
  W8Array(GameObjectYCoordHi,obj,seed*73+obj*19);
  W8Array(GameObjectAnimationFrame,obj,seed^obj);
  W8Array(GameObjectFootstepAnimIndex,obj,seed+obj*7);
  W8Array(ObjectBirdLevelAndType,obj,seed+obj);
 }
 if(protect_both){W8(GameObjectState,State_Invincible);W8(GameObjectState+1,State_Invincible);}
 /* Independently cover both player spawn inks, including all three tints. */
 W8(P5C2_Ram,seed);W8(P5C2_Ram+3,seed^0x11);
 memcpy(original,ram,sizeof original);
 memset(&frame,0,sizeof frame);
 frame.sprite_sink=sink_on?sink:0;frame.sink_context=(void *)0xbeef;
 frame.sprite_room=room_on?room:0;frame.players_first=order;frame.actor_rotation=rotation;frame.sprite_count=count;
 JoustViewFrame before=frame,after;
 stop_at=seed%12;memset(trace,0,sizeof trace);memset(calls,0,sizeof calls);memset(rooms,0,sizeof rooms);
 reference=0;view_birds_marker=1;JoustView_BirdRange(&frame,begin,end);view_birds_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
 if(zero){view_birds_error=3;return 0;}
 after=frame;
 if(memcmp(original,ram,sizeof original)){view_birds_error=4;return 0;}
 frame=before;reference=1;view_birds_marker=3;RefBirdRange(&frame,begin,end);view_birds_marker=4;
 if(memcmp(&frame,&after,sizeof frame) || calls[0]!=calls[1] || rooms[0]!=rooms[1] || memcmp(trace[0],trace[1],sizeof trace[0])){view_birds_error=5;return 0;}
 if(memcmp(original,ram,sizeof original)){view_birds_error=6;return 0;}
 view_birds_case++;return !view_birds_error;
}
int main(void){
 for(u16 state=0;state<256;state++)for(u8 s=0;s<32;s++){
  u8 seed=s*7+state;
  if(!run(state,seed,0,10,s%3,s*31,s&1,seed%66,1))goto bad;
 }
 for(u8 begin=0;begin<=10;begin++)for(u8 end=0;end<=10;end++)for(u8 rotation=0;rotation<8;rotation++)for(u8 order=0;order<3;order++)for(u8 active=0;active<2;active++)
  if(!run(State_Invincible,view_birds_case*37,begin,end,order,rotation,active,0,1))goto bad;
 static const u8 counts[]={0,1,62,63,64,65,255};
 for(u16 seed=0;seed<256;seed++)for(u8 count=0;count<7;count++)
  if(!run(seed&1?State_Invincible:State_Normal,seed,0,10,1,seed,seed&2,counts[count],seed&4))goto bad;
 protect_both=1;
 for(u16 seed=0;seed<256;seed++)for(u8 active=0;active<2;active++)
  if(!run(State_Normal,seed,0,10,1,seed,active,0,1))goto bad;
 view_birds_result=0xa5;for(;;){}
bad:view_birds_result=0x5a;for(;;){}
}
