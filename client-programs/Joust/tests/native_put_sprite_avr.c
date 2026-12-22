#include <string.h>
#include "joust7800_view.h"
#include "joust7800_ram.h"
#include "joust7800_consts.h"
#include "joust_prediction.h"
u8 joust_frontend_mode,joust_native_cell_count,joust_native_rejected[3];
u16 planned_work;
volatile u8 put_result,put_error,put_marker;
volatile u32 put_case;
static u8 original[JOUST7800_RAM_SIZE];
static u8 reference,ncalls[2],fail_at,empty;
struct Trace {JoustViewSprite sprite;JoustPreviewPose pose;u8 has_pose,count;u16 work;};
static struct Trace trace[2][3];
struct Admission {u8 seen,type,obj,end;u16 work_before,work_after;};
static struct Admission admission[2];
extern void JoustPutSprite(void *,const JoustViewSprite *),RefPutSprite(void *,const JoustViewSprite *);
static inline void clobber(void){
 __asm__ volatile("ldi r18,165\n\tmov r0,r18\n\tldi r19,61\n\tldi r20,237\n\tldi r21,116\n\tldi r22,31\n\tldi r23,186\n\tldi r24,205\n\tldi r25,53\n\tldi r26,218\n\tldi r27,72\n\tldi r30,242\n\tldi r31,24\n\t":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u8 JoustAppendCells(const JoustViewSprite *s,u8 count,const JoustPreviewPose *pose){
 u8 n=ncalls[reference]++;if(n>=3){put_error=4;return 255;}
 struct Trace *t=&trace[reference][n];t->sprite=*s;t->count=count;t->work=planned_work;t->has_pose=pose!=0;if(pose)t->pose=*pose;
 planned_work+=s->flags+37u;u8 result=count+(empty?0:s->type==0?4:1);
 if(fail_at==n+1 || result>38)result=255;clobber();return result;
}
void JoustAdmitSprite(u8 type,u8 obj,u8 end,u16 before){
 /* C's early feet failure performs this same rollback directly. Compare
  * append order and final visible state for that path, rather than inventing
  * an observable admission callback requirement for the old inline code. */
 if(end==255){planned_work=before;joust_native_rejected[0]++;}
 else{
  struct Admission *a=&admission[reference];a->seen=1;a->type=type;a->obj=obj;a->end=end;a->work_before=before;a->work_after=planned_work;
 }
 clobber();
}
#define MARK(n) do{__asm__ volatile("":::"memory");put_marker=(n);__asm__ volatile("":::"memory");}while(0)
static u8 run(u8 type,u8 obj,u8 seed){
 JoustViewSprite sprite={type,obj,0x10,0x20,(u8)(seed*29),(u8)(seed*37),16,16,(u8)(seed*7)};
 JoustPreviewPose pose={(u8)(seed&4?255:obj),(u8)(seed*71),(u8)(seed*13),(u8)(seed%3==2?255:seed%3),(u8)(seed+32)};
 if(obj<10){
  W8Array(GameObjectAlive,obj,seed&1);W8Array(GameObjectDirection,obj,seed%3==2?255:seed%3);
  W8Array(GameObjectXCoordHi,obj,seed*53);W8Array(GameObjectYCoordHi,obj,seed*11);
  W8Array(GameObjectState,obj,seed&2?State_Invincible:0);W8Array(ObjectBirdLevelAndType,obj,seed);
  W8Array(BirdObjectPaletteAndWidth,obj,seed);W8Array(RiderObjectPaletteAndWidth,obj,seed+(seed&8?1:0));
 }
 memcpy(original,ram,sizeof original);memset(trace,0,sizeof trace);memset(ncalls,0,sizeof ncalls);memset(admission,0,sizeof admission);
 fail_at=seed%4;empty=seed%13==0;u16 before=(u16)put_case*257;u8 count=seed%3==0?0:seed%3==1?33:37;
 joust_frontend_mode=(seed&16)?3:2;joust_native_cell_count=count;
 planned_work=before;joust_native_rejected[0]=seed;reference=0;
 MARK(1);JoustPutSprite(seed&32?0:&pose,&sprite);MARK(2);
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){put_error=1;return 0;}
 u16 work=planned_work;u8 rejected=joust_native_rejected[0];
 if(memcmp(original,ram,sizeof original)){put_error=3;return 0;}
 planned_work=before;joust_native_rejected[0]=seed;reference=1;
 MARK(3);RefPutSprite(seed&32?0:&pose,&sprite);MARK(4);
 if(work!=planned_work || rejected!=joust_native_rejected[0] || joust_native_cell_count!=count || ncalls[0]!=ncalls[1] || memcmp(trace[0],trace[1],sizeof trace[0]) || memcmp(admission,admission+1,sizeof admission[0])){put_error=2;return 0;}
 if(memcmp(original,ram,sizeof original)){put_error=3;return 0;}
 put_case++;return !put_error;
}
int main(void){
 memset(ram,0xa6,JOUST7800_RAM_SIZE);
 for(u8 type=0;type<11;type++)for(u8 obj=0;obj<(type?25:10);obj++)for(u16 seed=0;seed<128;seed++)if(!run(type,obj,seed))goto fail;
 put_result=0xa5;for(;;){}
fail:put_result=0x5a;for(;;){}
}
