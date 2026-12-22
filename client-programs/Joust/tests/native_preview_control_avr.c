#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_prediction.h"
#include "joust_frontend.h"
#include "joust_uzebox_input.h"
struct {u8 before[4],data[JOUST7800_RAM_SIZE],after[4];} world __attribute__((section(".bss.fixture_world")));
__asm__(".global ram\n.set ram,world+4");
static u8 expected[sizeof world],trace[48][3],saved_trace[48][3],count,variant,playing,slot,steps,load_count,step_count;
u8 joust_frontend_mode,CpuCarryFlag;
volatile u8 control_result,control_error,control_marker;
volatile u16 control_case;
struct {u8 before;JoustPreviewMotion m;u8 after;} motion;
struct {u8 before;JoustPreviewPose p;u8 after;} pose;
static u8 saved_motion[sizeof motion],saved_pose[sizeof pose];
extern bool RefStep(JoustPreviewMotion *,u8,u8);
extern void RefBuild(JoustPreviewPose *);
static void event(u8 code,u8 a,u8 b){
 if(count>=48){control_error=1;return;}trace[count][0]=code;trace[count][1]=a;trace[count++][2]=b;
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
#if defined(JOUST_PREVIEW_BUILD_TEST)
bool JoustNet_Playing(void){return playing;}
u8 JoustNet_Seat(void){event(1,slot,0);return slot;}
UzeboxRawInput UzeboxInput_ReadRaw(void){event(2,0,0);UzeboxRawInput r={(u16)(control_case*13),(u16)(control_case*17)};return r;}
u8 JoustNet_Preview(u8 raw,u8 *inputs){event(3,raw,0);load_count++;inputs[0]=control_case&7;inputs[1]=(control_case>>4)&7;return steps;}
void JoustPreview_Load(JoustPreviewMotion *v,u8 seat){event(4,seat,0);for(u8 i=0;i<sizeof *v;i++)((u8*)v)[i]=(u8)(control_case+i*7);}
bool JoustPreview_Step(JoustPreviewMotion *v,u8 pad,u8 seat){
 event(5,pad,seat);step_count++;v->x+=pad+3;v->y-=seat+7;
 v->air=(control_case>>10)&1;v->animation=control_case+step_count*19;v->foot=control_case+step_count*23;
 return !(((control_case>>9)%3)==step_count);
}
#elif !defined(JOUST_PREVIEW_REAL_LEAVES)
void JoustPreview_Input(JoustPreviewMotion *v,u8 pad){event(1,pad,0);v->xlo+=pad;if(variant&1)v->air^=1;}
bool JoustPreview_Supported(const JoustPreviewMotion *v){event(2,v->skid,v->air);return variant&2;}
static u8 collision(JoustPreviewCollision *c,u8 second){
 u8 hits[]={0,1,2,4,8,9,128,255};u8 hit=hits[(control_case>>(second?5:4))&7];
 c->uncertain=(variant>>(second?4:3))&1;c->x=control_case*7;c->y=control_case*11;c->flags=hit;
 return hit;
}
u8 JoustPreview_Probe(const JoustPreviewMotion *v,u8 point,JoustPreviewCollision *c){event(3,point,v->skid);return collision(c,0);}
u8 JoustPreview_Shallow(const JoustPreviewMotion *v,u8 seat,JoustPreviewCollision *c){event(4,seat,v->y);return collision(c,1);}
void JoustPreview_Bounce(JoustPreviewMotion *v,u8 hit,const JoustPreviewCollision *c){event(5,hit,0);v->x=c->x;v->y=c->y;v->xv^=0xa5;}
bool JoustPreview_Advance(JoustPreviewMotion *v,u8 seat){event(6,seat,v->air);v->x+=3;v->y+=7;return !(variant&4);}
void JoustPreview_Ground(JoustPreviewMotion *v){event(7,v->foot,v->air);v->foot++;}
#endif
static void reset(void){
 variant=control_case>>8;count=load_count=step_count=0;memset(trace,0,sizeof trace);
 memset(world.before,165,4);memset(world.after,90,4);CpuCarryFlag=90;
 for(u16 i=0;i<sizeof ram;i++)ram[i]=(u8)(i*37+control_case);
 memset(&pose,0x75,sizeof pose);memset(&motion,0x96,sizeof motion);
 for(u8 i=0;i<sizeof motion.m;i++)((u8*)&motion.m)[i]=(u8)(control_case+i*17);
 motion.m.air=(control_case>>2)&1;motion.m.skid=control_case&1?255:0;
 motion.m.y=(control_case>>4)%4==0?control_case&15:(u8)(control_case*7);
 motion.m.skip=(control_case>>7)&1;motion.m.xv=control_case>>3;motion.m.yvhi=control_case;
#ifdef JOUST_PREVIEW_REAL_LEAVES
 motion.m.x=26+control_case%165;motion.m.y=(control_case*7)%192;
 W8(PlatformPresentBitmask,control_case&127);W8(BridgeBurningWidth,control_case%49);
 RP(BirdPhysicsIndexMinByType)[3]=10;RP(BirdPhysicsIndexMaxByType)[3]=0;
#endif
 joust_frontend_mode=2;playing=1;slot=(control_case>>8)&1;steps=control_case%3;
 W8(GameActiveFlag,0);W8(DemoMode,0);
 for(u8 seat=0;seat<2;seat++){RP(GameObjectState)[seat]=4;RP(P0Lives)[seat]=4;RP(ObjectBirdLevelAndType)[seat]=3;ram[JOUST_PACKED_FLAGS_OFFSET+seat]|=1;}
 if(control_case>=4096)switch((control_case>>4)%9){
  case 0:joust_frontend_mode=3;break;case 1:playing=0;break;
  case 2:W8(GameActiveFlag,1);break;case 3:W8(DemoMode,1);break;
  case 4:slot=255;break;case 5:RP(GameObjectState)[slot]=0;break;
  case 6:ram[JOUST_PACKED_FLAGS_OFFSET+slot]&=254;break;
  case 7:RP(P0Lives)[slot]=255;break;case 8:RP(ObjectBirdLevelAndType)[slot]=2;break;
 }
}
static u8 run(u8 ref){
#if defined(JOUST_PREVIEW_BUILD_TEST)
 if(ref)RefBuild(&pose.p);else JoustPreview_Build(&pose.p);return 0;
#else
 u8 seat=(control_case>>3)%3,pad=control_case&15;
 return ref?RefStep(&motion.m,pad,seat):JoustPreview_Step(&motion.m,pad,seat);
#endif
}
int main(void){
 for(control_case=0;control_case<8192;control_case++){
  reset();control_marker=1;u8 a=run(0);control_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  memcpy(expected,&world,sizeof world);memcpy(saved_trace,trace,sizeof trace);memcpy(saved_pose,&pose,sizeof pose);memcpy(saved_motion,&motion,sizeof motion);
  u8 sc=count,sl=load_count,ss=step_count,carry=CpuCarryFlag;
  reset();control_marker=3;u8 b=run(1);control_marker=4;
  if(control_error || zero || a!=b || sc!=count || sl!=load_count || ss!=step_count || carry!=CpuCarryFlag || memcmp(expected,&world,sizeof world) || memcmp(saved_trace,trace,sizeof trace) || memcmp(saved_pose,&pose,sizeof pose) || memcmp(saved_motion,&motion,sizeof motion)){
   control_error=2;control_result=0x5a;for(;;){}
  }
 }
 control_result=0xa5;for(;;){}
}

