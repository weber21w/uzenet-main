#include <string.h>
#include "joust7800_view.h"
#include "joust_prediction.h"
#include "joust_frontend.h"
#include "joust_net.h"
typedef char control_mode_abi[(JGAME==2 && JPAUSE==3 && JDEMO==5 &&
 JNET_UPLOAD==15 && JNET_DOWNLOAD==16 && JNET_JOIN_COMMIT==17)?1:-1];
u8 joust_native_object_plan[8],joust_native_command[4];
JoustPreviewPose joust_native_plan_preview;
u8 joust_native_stream_phase,joust_native_candidate_blits,joust_native_tile_limit;
u8 joust_native_cell_count,joust_native_sprite_overflow,joust_native_rejected[3];
u8 joust_native_blit_count,joust_frontend_mode,joust_network_phase,joust_native_rotation,i;
u16 planned_work,joust_native_admitted_birds;
u8 sprites[152],joust_native_tile_scratch[58];
struct {u8 before[8],pixels[460],after[8];} arena __attribute__((section(".bss.arena")));
__asm__(".global vram\n.set vram,arena+8");
volatile u8 control_result,control_error;
volatile u32 control_case;
static u8 lines,bg_count,mutate,seed,called;
static u16 stats,events;
extern void JoustStreamCell(void),JoustObjectPlanReset(void),JoustPlanObjects(void),ProcessSprites(void);
extern u8 *JoustBorrowWorkspace(void);
extern bool JoustSpriteRoom(void *),JoustDrawRoom(void *);
static void event(u8 n){events=(events<<4)|n;}
u8 JoustBlankLinesRemaining(void){return lines;}
u16 JoustMarkCellsAndBlits(const void *command,u8 count,u8 *map){
 if(command!=joust_native_command || count!=1 || map!=joust_native_tile_scratch)control_error=1;
 event(1);called++;return stats;
}
void JoustBlitCommand(void){event(2);called++;}
void JoustSeedBackground(void){
 event(1);memset(joust_native_tile_scratch,seed,58);
}
u8 JoustCountBackgroundCells(const u8 *map,u8 n){
 if(map!=joust_native_tile_scratch || n!=58)control_error=2;
 event(2);return bg_count;
}
void JoustPreview_Build(JoustPreviewPose *pose){
 if(pose!=&joust_native_plan_preview)control_error=3;
 memset(pose,seed,5);event(3);
 if(mutate){joust_network_phase++;joust_native_rotation+=2;}
}
void JoustPlanSprite(void *context,const JoustViewSprite *sprite){
 if(context!=&joust_native_plan_preview || sprite!=(void *)sprites)control_error=4;
 joust_native_object_plan[0]=seed;
 joust_native_object_plan[1]=seed^255;
}
void JoustDrawPlannedSprite(void *context,const JoustViewSprite *sprite){
 if(context!=&joust_native_plan_preview || sprite!=(void *)sprites)control_error=5;
 joust_native_blit_count=29;i=17;joust_native_rotation+=3;
}
void JoustView_VisitNativeCommands(void (*sink)(void *,const JoustViewSprite *),void *context,u8 rotation,bool (*room)(void *)){
 event(4);called++;
 if(context!=&joust_native_plan_preview || rotation!=joust_native_rotation)control_error=6;
 if(sink==JoustPlanSprite){if(room!=JoustSpriteRoom)control_error=7;}
 else if(sink==JoustDrawPlannedSprite){if(room!=JoustDrawRoom || !room(context))control_error=8;}
 else control_error=9;
 sink(context,(void *)sprites);
}
static u8 game(u8 mode){return mode==JGAME || mode==JPAUSE || mode==JDEMO;}
int main(void){
#if WITH_UZENET
 if(JoustNet_Workspace!=JoustBorrowWorkspace || JoustScores_Data!=JoustBorrowWorkspace){control_error=21;goto bad;}
#endif
 /* Every mode and transfer byte: arbitrary values retain exact C predicates. */
 for(u16 mode=0;mode<256;mode++)for(u16 phase=0;phase<256;phase++){
  joust_frontend_mode=mode;joust_network_phase=phase;
  joust_native_stream_phase=201;joust_native_tile_limit=123;
  memset(joust_native_object_plan,0xa6,8);
  JoustObjectPlanReset();
  u8 reserve=!game(mode) || (mode&3)==3;
#if WITH_UZENET
  reserve|=phase>=15 && phase<=17;
#endif
  if(joust_native_stream_phase || joust_native_tile_limit!=(reserve?49:54)){control_error=10;goto bad;}
  for(u8 n=0;n<8;n++)if(joust_native_object_plan[n]){control_error=11;goto bad;}
  control_case++;
 }
 /* Exact 12-line boundary, stop bit, 254-cell sentinel and counter wrap. */
 static const u8 counts[]={0,1,253,254,255};
 for(u16 remaining=0;remaining<256;remaining++)for(u8 c=0;c<5;c++)for(u8 stop=0;stop<2;stop++)for(u8 wrap=0;wrap<2;wrap++){
  lines=remaining;joust_native_cell_count=counts[c];
  joust_native_sprite_overflow=37|(stop?128:0);
  joust_native_rejected[0]=21;joust_native_rejected[1]=43;joust_native_rejected[2]=wrap?255:0;
  u8 want_flag=37|((stop || remaining<12)?128:0),want_count=(wrap?255:0)+(remaining<12);
  u8 want=!(want_flag&128) && counts[c]<254;
  if(JoustSpriteRoom((void *)0xbeef)!=want || joust_native_sprite_overflow!=want_flag ||
     joust_native_rejected[2]!=want_count || joust_native_rejected[0]!=21 || joust_native_rejected[1]!=43){control_error=12;goto bad;}
  control_case++;
 }
 /* All stream-phase and accumulator bytes; only phase one draws. */
 for(u16 phase=0;phase<256;phase++)for(u16 acc=0;acc<256;acc++){
  joust_native_stream_phase=phase;joust_native_candidate_blits=acc;
  events=called=0;stats=(phase<<8)|acc;
  JoustStreamCell();
  if(events!=(phase==1?2:1) || called!=1 || joust_native_candidate_blits!=(u8)(acc+(phase==1?0:phase))){control_error=13;goto bad;}
  control_case++;
 }
 static const u8 backgrounds[]={0,1,12,49,54,127,128,255};
 for(u16 phase=0;phase<256;phase++)for(u8 b=0;b<8;b++)for(u8 change=0;change<2;change++){
  joust_network_phase=phase;bg_count=backgrounds[b];mutate=change;seed=phase*13+b;
  joust_native_rotation=phase;events=called=0;
  memset(joust_native_object_plan,0,8);memset(&joust_native_plan_preview,0,5);
  joust_native_sprite_overflow=255;planned_work=0xffff;joust_native_admitted_birds=0xffff;
  JoustPlanObjects();
  u8 after_phase=phase+change,skip=0;
#if WITH_UZENET
  skip=after_phase>=15 && after_phase<=17;
#endif
  if(events!=(skip?0x123:0x1234) || called!=!skip ||
     joust_native_sprite_overflow!=bg_count || planned_work!=(bg_count&127u)*8u ||
     joust_native_admitted_birds!=(skip?0:(u16)seed|((u16)((seed^255)&3)<<8))){control_error=14;goto bad;}
  for(u8 n=0;n<58;n++)if(joust_native_tile_scratch[n]!=seed){control_error=15;goto bad;}
  for(u8 n=0;n<5;n++)if(((u8 *)&joust_native_plan_preview)[n]!=seed){control_error=16;goto bad;}
  control_case++;
 }
 static const u8 rotations[]={0,1,254,255},phases[]={0,1,2,255};
 for(u16 mode=0;mode<256;mode++)for(u8 r=0;r<4;r++)for(u8 p=0;p<4;p++){
  joust_frontend_mode=mode;joust_native_rotation=rotations[r];joust_native_stream_phase=phases[p];
  joust_native_blit_count=123;i=234;called=events=0;
  ProcessSprites();
  if(called!=game(mode) || events!=(game(mode)?4:0) ||
     joust_native_stream_phase!=(game(mode)?1:phases[p]) ||
     joust_native_rotation!=(u8)(rotations[r]+1+(game(mode)?3:0)) ||
     joust_native_blit_count!=(game(mode)?29:0) || i!=(game(mode)?17:0)){control_error=17;goto bad;}
  control_case++;
 }
 for(u16 limit=0;limit<256;limit++)for(u8 pattern=0;pattern<4;pattern++){
  memset(&arena,0xa6,sizeof arena);memset(sprites,0x71,sizeof sprites);
  for(u16 n=0;n<460;n++)arena.pixels[n]=n+pattern*73;
  joust_native_tile_limit=limit;
  u8 *borrowed;
#if WITH_UZENET
  borrowed=(pattern%3==0)?JoustNet_Workspace():(pattern%3==1)?JoustScores_Data():JoustBorrowWorkspace();
#else
  borrowed=JoustBorrowWorkspace();
#endif
  if(borrowed!=sprites || joust_native_tile_limit!=(limit>49?49:limit)){control_error=18;goto bad;}
  for(u16 n=0;n<460;n++){
   u8 old=n+pattern*73,want=limit>49 && old>=49 && old<128?128:old;
   if(arena.pixels[n]!=want){control_error=19;goto bad;}
  }
  for(u8 n=0;n<8;n++)if(arena.before[n]!=0xa6 || arena.after[n]!=0xa6){control_error=20;goto bad;}
  for(u8 n=0;n<152;n++)if(sprites[n]!=0x71){control_error=21;goto bad;}
  control_case++;
 }
 {u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){control_error=22;goto bad;}}
 if(control_error)goto bad;
 control_result=0xa5;for(;;){}
bad:control_result=0x5a;for(;;){}
}
