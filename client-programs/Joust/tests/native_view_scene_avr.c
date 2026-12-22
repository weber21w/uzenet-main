#include <string.h>
#include "joust7800_view.h"
volatile u8 scene_result,scene_error,scene_marker;
volatile u32 scene_case;
static u8 seed,mutate,reference,calls[2];
static struct Record { JoustViewFrame frame; u8 kind,begin,end; } trace[2][7];
extern void JoustView_VisitNativeCommands(void (*)(void *,const JoustViewSprite *),void *,u8,bool (*)(void *));
static void sink(void *p,const JoustViewSprite *s){(void)p;(void)s;}
static bool room(void *p){return p!=0;}
static void record(JoustViewFrame *f,u8 kind,u8 begin,u8 end){
 u8 index=calls[reference]++;
 if(index>=7){scene_error=1;return;}
 trace[reference][index].frame=*f;trace[reference][index].kind=kind;
 trace[reference][index].begin=begin;trace[reference][index].end=end;
 if(mutate){f->actor_rotation+=37;f->sprite_count+=seed+index;f->players_first^=3;}
 __asm__ volatile("ldi r18,165\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
void JoustView_BirdRange(JoustViewFrame *f,u8 begin,u8 end){record(f,0,begin,end);}
void JoustView_Pterries(JoustViewFrame *f){record(f,1,0,0);}
void JoustView_EggRiders(JoustViewFrame *f){record(f,2,0,0);}
void JoustView_Effects(JoustViewFrame *f){record(f,3,0,0);}
void JoustView_Flames(JoustViewFrame *f){record(f,4,0,0);}
static void ref(void (*s)(void *,const JoustViewSprite *),void *ctx,u8 rotation,bool (*r)(void *)){
 JoustViewFrame f;memset(&f,0,sizeof f);f.sprite_sink=s;f.sink_context=ctx;
 f.players_first=1;f.actor_rotation=rotation;f.sprite_room=r;
 JoustView_BirdRange(&f,0,2);JoustView_BirdRange(&f,2,10);
 if(rotation&1){JoustView_Pterries(&f);JoustView_EggRiders(&f);}
 else{JoustView_EggRiders(&f);JoustView_Pterries(&f);}
 f.players_first=2;JoustView_BirdRange(&f,2,10);f.players_first=1;
 JoustView_Effects(&f);JoustView_Flames(&f);
}
int main(void){
 for(u16 rotation=0;rotation<256;rotation++)for(u8 mode=0;mode<8;mode++){
  seed=rotation;mutate=mode&1;memset(trace,0,sizeof trace);calls[0]=calls[1]=0;
  void (*s)(void *,const JoustViewSprite *)=mode&2?sink:0;
  void *ctx=mode&4?(void *)0xbeef:0;
  reference=0;scene_marker=1;JoustView_VisitNativeCommands(s,ctx,seed,room);scene_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)scene_error=2;
  reference=1;scene_marker=3;ref(s,ctx,seed,room);scene_marker=4;
  if(calls[0]!=7 || calls[1]!=7 || memcmp(trace[0],trace[1],sizeof trace[0]))scene_error=3;
  if(scene_error){scene_result=0x5a;for(;;){}}
  scene_case++;
 }
 scene_result=0xa5;for(;;){}
}
