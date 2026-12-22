#include <string.h>
#include "joust7800_view.h"
#include "joust_prediction.h"
#include "joust_net.h"
u8 joust_native_cell_count,joust_native_sprite_overflow,planned_blits,joust_native_rejected[3];
u8 joust_native_blit_count,joust_frontend_mode,rotation,joust_network_phase,i;
u16 planned_work,joust_native_admitted_birds;
struct {u8 before[8],bits[58],after[8];} arena __attribute__((section(".bss.arena")));
__asm__(".global joust_native_tile_scratch\n.set joust_native_tile_scratch,arena+8");
#define tile_map arena.bits
#define sprite_count joust_native_cell_count
#define tile_count (joust_native_sprite_overflow&127u)
#define admitted_birds joust_native_admitted_birds
bool JoustFrontend_Title(void);
void JoustSeedBackground(void);
#define seed_background JoustSeedBackground
u8 JoustCompositorLines(u16,u8,u8);
#define CompositorLines JoustCompositorLines
u16 JoustMarkCellsAndBlits(const void *,u8,u8 *);
void JoustPutSprite(void *,const JoustViewSprite *);
static bool sprite_room(void *p){(void)p;return true;}
extern u8 vram[],sprites[];
#define VRAM_SIZE 460
u8 vram[460];
struct {u8 before[8],tiles[54*32],after[8];} borrowed __attribute__((section(".bss.borrowed_tiles")));
__asm__(".global sprites\n.set sprites,borrowed+8+54*32-152");
#define JOUST_C_OBJECT_PLAN_REFERENCE 1
#define JOUST_C_OBJECT_CONTROL_REFERENCE 1
#include "native_object_plan.h"
extern void JoustPlanSprite(void *,const JoustViewSprite *);
volatile u8 plan_result,plan_error;
volatile u8 plan_marker;
volatile u32 plan_case;
static u8 commands[6][4],line_count,empty,fail;
void JoustBlitCommand(void){plan_error=9;}
u8 JoustCompositorLines(u16 work,u8 tiles,u8 blits){(void)work;(void)tiles;(void)blits;return line_count;}
void JoustPutSprite(void *context,const JoustViewSprite *sprite){
 (void)context;(void)sprite;
 if(empty)return;
 for(u8 n=0;n<6;n++){
  memcpy(joust_native_command,commands[n],4);planned_work+=7u+commands[n][2];JoustStreamCell();
 }
 joust_native_candidate_end=fail?255:sprite_count+6;
}
static u8 population(const u8 *p){u8 count=0;for(u8 n=0;n<58;n++){u8 v=p[n];while(v){v&=v-1;count++;}}return count;}
static u8 run(u8 mask,u8 mix,u8 position,u8 limit,u8 timed,u8 implementation){
 memset(&arena,0xa6,sizeof arena);
 for(u8 n=0;n<58;n++)tile_map[n]=(mix&1)?(u8)(n*37+mix):0;
 for(u8 n=0;n<8;n++)joust_native_object_plan[n]=mix*13+n;
 for(u8 n=0;n<6;n++){
  commands[n][0]=((mix&2)?n*24:position*17)&255;
  commands[n][1]=((mix&4)?n*24:position*19)%176;
  commands[n][2]=n*29+mix;commands[n][3]=mask<<2;
  u8 x=commands[n][0],row=commands[n][1]>>3,col=x>>3;
  if(x>=160 && x<248)commands[n][3]=0;
  if(col==19)commands[n][3]&=~0x28;
  if(x>=248)commands[n][3]&=~0x14;
  if(row==22)commands[n][3]&=~0x30;
 }
 u8 before_bits[58],expected_bits[58],before_plan[8];
 memcpy(before_bits,tile_map,58);memcpy(expected_bits,tile_map,58);memcpy(before_plan,joust_native_object_plan,8);
 u8 type=plan_case%11,obj;
 switch(type){case 0:obj=plan_case%10;break;case 1:case 2:obj=13+plan_case%12;break;case 3:obj=10+plan_case%3;break;case 4:obj=0;break;case 5:case 8:obj=plan_case%2;break;case 6:obj=plan_case%6;break;case 7:obj=plan_case%12;break;default:obj=plan_case%3;}
 static const u8 bases[]={0,12,0,0,45,37,39,46,61,255,58};u8 key=type==9?255:bases[type]+obj;
 JoustViewSprite sprite={type,obj,0,0,0,0,0,0,0};
 static const u8 lines[]={0,65,66,255};
 line_count=lines[timed];empty=plan_case%11==0;fail=plan_case%7==0;
 sprite_count=plan_case%201;planned_blits=plan_case*17;planned_work=(u16)plan_case*257;
 joust_native_sprite_overflow=(plan_case&1?128:0)|(mix%7);joust_native_tile_limit=limit;
 for(u8 n=0;n<3;n++)joust_native_rejected[n]=plan_case+n;
 u8 old_count=sprite_count,old_blits=planned_blits,old_overflow=joust_native_sprite_overflow,old_rejected[3];u16 old_work=planned_work;
 memcpy(old_rejected,joust_native_rejected,3);u16 expected_work=old_work;u8 blits=0;
 if(key<63 && !empty)for(u8 n=0;n<6;n++){
  u8 x=commands[n][0],y=commands[n][1],flags=commands[n][3];u16 cell=(y>>3)*20u+(x>>3);if(x>=248)cell-=32;
  expected_work+=7u+commands[n][2];
  for(u8 q=0;q<4;q++)if(flags&(4u<<q)){
   u16 at=cell+(q&1)+((q&2)?20:0);expected_bits[at>>3]|=1u<<(at&7);blits++;
  }
 }
 u8 added=population(expected_bits)-population(before_bits),reason=0;
 if(key<63 && !empty){
  if(fail)reason=1;
  else if(added>12 || (old_overflow&127u)+added>limit)reason=2;
  else if(line_count>65 && key>1)reason=3;
 }
 plan_marker=implementation?3:1;
 if(implementation)plan_sprite(0,&sprite);else JoustPlanSprite(0,&sprite);
 plan_marker=implementation?4:2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){plan_error=1;return 0;}
 u8 accepted=key<63 && !empty && !reason;
 if(accepted)before_plan[key>>3]|=1u<<(key&7);
 if(reason)old_rejected[reason-1]++;
 if(accepted){old_count+=6;old_blits+=blits;old_overflow=(old_overflow&128u)|((old_overflow&127u)+added);}
 if(sprite_count!=old_count || planned_blits!=old_blits || joust_native_sprite_overflow!=old_overflow ||
    planned_work!=(reason?old_work:expected_work) || memcmp(joust_native_rejected,old_rejected,3) ||
    memcmp(tile_map,accepted?expected_bits:before_bits,58) || memcmp(joust_native_object_plan,before_plan,8)){plan_error=2;return 0;}
 for(u8 n=0;n<8;n++)if(arena.before[n]!=0xa6 || arena.after[n]!=0xa6){plan_error=3;return 0;}
 return !plan_error;
}
int main(void){
 static const u8 limits[]={0,12,49,54};
 for(u8 mask=0;mask<16;mask++)for(u8 mix=0;mix<16;mix++)for(u8 pos=0;pos<8;pos++)for(u8 lim=0;lim<4;lim++)for(u8 t=0;t<4;t++){
  for(u8 implementation=0;implementation<2;implementation++)if(!run(mask,mix,pos,limits[lim],t,implementation))goto bad;
  plan_case++;
 }
 for(u8 reserved=0;reserved<2;reserved++){
  memset(&borrowed,0xa6,sizeof borrowed);
  for(u16 n=0;n<460;n++)vram[n]=n;
  joust_native_tile_limit=reserved?49:54;
  if(JoustBorrowWorkspace()!=borrowed.tiles+54*32-152 || joust_native_tile_limit!=49){plan_error=4;goto bad;}
  for(u16 n=0;n<460;n++){
   u8 old=n,want=!reserved && old>=49 && old<128?128:old;
   if(vram[n]!=want){plan_error=5;goto bad;}
  }
  for(u16 n=0;n<sizeof borrowed;n++)if(((u8 *)&borrowed)[n]!=0xa6){plan_error=6;goto bad;}
 }
 plan_result=0xa5;for(;;){}
bad:plan_result=0x5a;for(;;){}
}
