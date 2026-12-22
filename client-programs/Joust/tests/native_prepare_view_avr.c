#include <string.h>
#include "joust7800_types.h"
volatile u8 prepare_result,prepare_error,prepare_marker;
volatile u32 prepare_case;
u8 joust_native_cell_count,joust_native_sprite_overflow,planned_blits,joust_native_rejected[3];
u16 joust_native_admitted_birds,planned_work;
u8 joust_native_object_plan[8],joust_native_stream_phase,joust_native_tile_limit,joust_frontend_mode;
struct {u8 before[8],map[MAP_BYTES],after[8];} arena __attribute__((section(".bss.arena")));
__asm__(".global joust_native_tile_scratch\n.set joust_native_tile_scratch,arena+8");
static u8 seed,next_mode,reset_calls,plan_calls,reference;
static u16 events;
struct Snapshot {u8 cells,overflow,blits,rejected[3],plan[8],phase,limit,mode,reset_calls,plan_calls;u16 birds,work,events;u8 arena[MAP_BYTES+16];};
extern void joust_native_build_view(void),JoustSeedBackground(void),RefPrepare(void),RefSeed(void);
static void clobber(void){
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
void JoustObjectPlanReset(void){
 if(joust_native_cell_count || joust_native_sprite_overflow || joust_native_admitted_birds || planned_blits || planned_work || joust_native_rejected[0] || joust_native_rejected[1] || joust_native_rejected[2])prepare_error=1;
 for(u8 i=0;i<MAP_BYTES;i++)if(arena.map[i])prepare_error=2;
 for(u8 i=0;i<8;i++)if(arena.before[i]!=(u8)(seed^0xa5) || arena.after[i]!=(u8)(seed^0xa5))prepare_error=3;
 reset_calls++;events=events*16+1;
 memset(joust_native_object_plan,seed+joust_frontend_mode,8);joust_native_stream_phase=seed^joust_frontend_mode;joust_native_tile_limit=joust_frontend_mode+17;
 joust_frontend_mode=next_mode;clobber();
}
void JoustPlanObjects(void){
 plan_calls++;events=events*16+2;joust_native_cell_count=seed+31;planned_work=(u16)seed*257+91;clobber();
}
void JoustMarkBackgroundTile(void *ctx,u8 x,u8 y,u8 tile){
 if(ctx || x!=seed || y!=(u8)(seed+1) || tile!=(u8)(seed+2))prepare_error=4;
 events=events*16+4;arena.map[0]=tile;clobber();
}
void JoustMarkShakeSpan(void *ctx,u8 left,u8 right,u8 row,s8 shift){
 if(ctx || left!=seed || right!=(u8)(seed+3) || row!=(u8)(seed+4) || shift!=(s8)(seed+5))prepare_error=5;
 events=events*16+6;arena.map[MAP_BYTES-1]=shift;clobber();
}
void JoustView_VisitBackgroundPatches(void (*sink)(void *,u8,u8,u8),void *ctx){
 if(ctx || sink!=JoustMarkBackgroundTile)prepare_error=6;
 events=events*16+3;sink(ctx,seed,seed+1,seed+2);clobber();
}
void JoustView_VisitShakeSpans(void (*sink)(void *,u8,u8,u8,s8),void *ctx){
 if(ctx || sink!=JoustMarkShakeSpan)prepare_error=7;
 events=events*16+5;sink(ctx,seed,seed+3,seed+4,seed+5);clobber();
}
static void init(u8 mode){
 memset(&arena,seed^0xa5,sizeof arena);joust_native_cell_count=seed;joust_native_sprite_overflow=seed+1;
 joust_native_admitted_birds=(u16)seed*257;planned_blits=seed+2;planned_work=(u16)(seed+3)*257;
 memset(joust_native_rejected,seed+4,3);memset(joust_native_object_plan,seed+5,8);
 joust_native_stream_phase=seed+6;joust_native_tile_limit=seed+7;joust_frontend_mode=mode;events=reset_calls=plan_calls=0;
}
static void capture(struct Snapshot *s){
 memset(s,0,sizeof *s);s->cells=joust_native_cell_count;s->overflow=joust_native_sprite_overflow;s->blits=planned_blits;
 s->birds=joust_native_admitted_birds;s->work=planned_work;s->phase=joust_native_stream_phase;s->limit=joust_native_tile_limit;s->mode=joust_frontend_mode;
 s->events=events;s->reset_calls=reset_calls;s->plan_calls=plan_calls;memcpy(s->rejected,joust_native_rejected,3);memcpy(s->plan,joust_native_object_plan,8);memcpy(s->arena,&arena,sizeof arena);
}
static u8 run(u8 mode,u8 entry){
 struct Snapshot actual,expected;seed=mode^next_mode;
 reference=0;init(mode);prepare_marker=1;if(entry)JoustSeedBackground();else joust_native_build_view();prepare_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)prepare_error=8;capture(&actual);
 reference=1;init(mode);prepare_marker=3;if(entry)RefSeed();else RefPrepare();prepare_marker=4;capture(&expected);
 if(memcmp(&actual,&expected,sizeof actual))prepare_error=9;
 if(!entry && (reset_calls!=1 || plan_calls!=(next_mode==2 || next_mode==3 || next_mode==5)))prepare_error=10;
 if(entry && events!=0x3456)prepare_error=11;
 prepare_case++;return !prepare_error;
}
int main(void){
 for(u16 mode=0;mode<256;mode++)for(u16 next=0;next<256;next++){next_mode=next;if(!run(mode,0))goto bad;}
 for(u16 mode=0;mode<256;mode++){next_mode=mode*73;if(!run(mode,1))goto bad;}
 prepare_result=0xa5;for(;;){}
bad:prepare_result=0x5a;for(;;){}
}
