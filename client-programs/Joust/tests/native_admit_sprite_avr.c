#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
struct Command {u8 x,y,tile,flags;};
struct Arena {u8 before[8];struct Command commands[38];u8 bits[58],after[8];};
struct Arena arena[2] __attribute__((section(".bss.admit_arena")));
struct State {u8 count,overflow,blits,rejected[3];u16 birds,work;} state __attribute__((section(".bss.admit_state")));
__asm__(".global sprites\n.set sprites,arena+8\n.global joust_native_tile_scratch\n.set joust_native_tile_scratch,arena+160\n"
 ".global joust_native_cell_count\n.set joust_native_cell_count,state\n.global joust_native_sprite_overflow\n.set joust_native_sprite_overflow,state+1\n"
 ".global planned_blits\n.set planned_blits,state+2\n.global joust_native_rejected\n.set joust_native_rejected,state+3\n"
 ".global joust_native_admitted_birds\n.set joust_native_admitted_birds,state+6\n.global planned_work\n.set planned_work,state+8");
volatile u8 admit_result,admit_error,admit_marker;
volatile uint32_t admit_case;
static u8 reference,ncalls[2],forced_lines,force_budget,seed;
struct Trace {u8 kind,a,b;u16 work;u8 count,overflow,blits,rejected[3];};
static struct Trace trace[2][4];
extern void JoustAdmitSprite(u8,u8,u8,u16),RefAdmitSprite(u8,u8,u8,u16);
extern u16 RealJoustMarkCellsAndBlits(const void *,u8,u8 *);
extern u8 RealJoustCompositorLines(u16,u8,u8);
static inline void clobber(void){
 __asm__ volatile("ldi r18,165\n\tmov r0,r18\n\tldi r19,61\n\tldi r20,237\n\tldi r21,116\n\tldi r22,31\n\tldi r23,186\n\tldi r24,205\n\tldi r25,53\n\tldi r26,218\n\tldi r27,72\n\tldi r30,242\n\tldi r31,24\n\t":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void record(u8 kind,u8 a,u8 b){
 u8 n=ncalls[reference]++;if(n>=4){admit_error=4;return;}
 struct Trace *t=&trace[reference][n];t->kind=kind;t->a=a;t->b=b;t->work=state.work;
 t->count=state.count;t->overflow=state.overflow;t->blits=state.blits;memcpy(t->rejected,state.rejected,3);
}
u16 JoustMarkCellsAndBlits(const void *p,u8 count,u8 *bits){
 u16 offset=(const struct Command *)p-arena[reference].commands;
 if(offset>38 || count>38-offset || bits!=arena[reference].bits){admit_error=5;return 0;}
 record(0,offset,count);u16 result=RealJoustMarkCellsAndBlits(p,count,bits);clobber();return result;
}
u8 JoustCompositorLines(u16 work,u8 tiles,u8 blits){
 if(work!=state.work)admit_error=6;
 record(1,tiles,blits);u8 result=RealJoustCompositorLines(work,tiles,blits);
 if(force_budget)result=forced_lines;clobber();return result;
}
void JoustSeedBackground(void){
 record(2,0,0);
 for(u8 n=0;n<58;n++){
  if(arena[reference].bits[n])admit_error=7;
  arena[reference].bits[n]=((n+seed)%11==0)?(1u<<((n+seed)&7)):0;
 }
 clobber();
}
#define MARK(n) do{__asm__ volatile("":::"memory");admit_marker=(n);__asm__ volatile("":::"memory");}while(0)
static u8 run(u8 first,u8 end,u8 tiles,u8 lines,u8 pattern,u8 forced){
 memset(arena,0xa6,sizeof arena);memset(trace,0,sizeof trace);memset(ncalls,0,sizeof ncalls);
 force_budget=forced;forced_lines=lines;seed=admit_case;
 for(u8 n=0;n<38;n++){
  struct Command *c=&arena[0].commands[n];
  c->x=(n%10)*16+((pattern&1)?7:0);c->y=(n/10)*16+((pattern&2)?7:0);c->tile=n*17;
  c->flags=(pattern&4)?(u8)(n<<2):60;
 }
 for(u8 n=0;n<58;n++)arena[0].bits[n]=(pattern&8)?n*37+seed:0;
 memcpy(arena+1,arena,sizeof arena[0]);
 state.count=first;state.overflow=tiles|((pattern&1)?128:0);state.blits=seed*19;
 state.rejected[0]=seed;state.rejected[1]=seed+1;state.rejected[2]=seed+2;state.birds=(u16)seed*257;state.work=(u16)admit_case*257;
 struct State before=state;u16 work=before.work^0xa539;u8 type=admit_case%11,obj=admit_case%10;
 reference=0;MARK(1);JoustAdmitSprite(type,obj,end,work);MARK(2);
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){admit_error=1;return 0;}
 struct State after=state;state=before;reference=1;
 MARK(3);RefAdmitSprite(type,obj,end,work);MARK(4);
 if(memcmp(&after,&state,sizeof state) || ncalls[0]!=ncalls[1] || memcmp(trace[0],trace[1],sizeof trace[0]) || memcmp(arena,arena+1,sizeof arena[0])){admit_error=2;return 0;}
 for(u8 n=0;n<8;n++)if(arena[0].before[n]!=0xa6 || arena[0].after[n]!=0xa6){admit_error=3;return 0;}
 admit_case++;return !admit_error;
}
int main(void){
 for(u8 tiles=TEST_TILE_FIRST;tiles<TEST_TILE_LAST;tiles++)for(u16 lines=0;lines<256;lines++){
  u8 p=(tiles^lines)&1;
  if(!run(p?33:0,p?38:5,tiles,lines,p,1))goto fail;
 }
#if TEST_TILE_FIRST == 0
 for(u8 first=0;first<=38;first++)for(u8 end=first;end<=38;end++)for(u8 p=0;p<4;p++)
  if(!run(first,end,(first*7+end)%128,end*7,p*5,0))goto fail;
 for(u8 t=0;t<128;t++){
  if(!run(0,38,t,55,t&15,1) || !run(t%39,255,t,56,t&15,1))goto fail;
 }
#endif
 admit_result=0xa5;for(;;){}
fail:admit_result=0x5a;for(;;){}
}
