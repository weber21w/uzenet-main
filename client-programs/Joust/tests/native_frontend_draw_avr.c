#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#include <string.h>
u8 ram[JOUST7800_RAM_SIZE],joust_frontend_mode,joust_title_option;
volatile u8 draw_result,draw_error,draw_marker;
volatile u16 draw_case;
static u8 expected[JOUST7800_RAM_SIZE],events[192][4],workspace[112],names[16];
static u8 count,saved_count,reference,variant,phase,status,reason,playing,stalled;
extern void RefDraw(void (*)(void*,u8,u8,u8)),RefBoot(void (*)(void*,u8,u8,u8)),JoustNativeDrawFrontend(void);
static void clobber(void){
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void event(u8 code,u8 x,u8 y,u8 tile){
 if(count>=192){draw_error=1;return;}
 if(reference){if(events[count][0]!=code || events[count][1]!=x || events[count][2]!=y || events[count][3]!=tile)draw_error=2;}
 else{events[count][0]=code;events[count][1]=x;events[count][2]=y;events[count][3]=tile;}
 count++;clobber();
}
static void tile(void *ctx,u8 x,u8 y,u8 value){
 if(ctx)draw_error=3;event(1,x,y,value);
 if(variant&2){
  workspace[(count*7)%32]^=37;
  joust_title_option^=128;
  if(count%11==0)joust_frontend_mode=(joust_frontend_mode+1)%10;
  W8(PrevResetState,(R8(PrevResetState)+1)%5);
 }
}
void JoustPutBackgroundTile(void *ctx,u8 x,u8 y,u8 value){tile(ctx,x,y,value);}
u8 JoustFrontendGlyph(u8 c){return (u8)(c-'A')<26?c-'A'+23:(u8)(c-'0')<10?c-'0'+1:c=='-'?49:c=='<'?50:c=='>'?51:c=='?'?52:c==','?53:c=='.'?54:0;}
u8 *JoustLocalScores_Workspace(void){event(2,0,0,0);return workspace;}
u8 JoustNet_Phase(void){return phase;}
bool JoustNet_Playing(void){return playing;}
bool JoustNet_Stalled(void){event(3,0,0,0);return stalled;}
u8 JoustNet_Status(void){event(4,0,0,0);return status;}
u8 JoustNet_Reason(void){event(5,0,0,0);return reason;}
const u8 *JoustNet_Name(u8 seat){event(6,seat,0,0);return names+seat*8;}
u8 *JoustScores_Data(void){event(7,0,0,0);return workspace;}
static void reset(void){
 count=0;variant=draw_case/30;
 joust_frontend_mode=draw_case%10;joust_title_option=draw_case;
 phase=(variant%2)?15+variant%3:variant%40;status=(draw_case/10)%10;
 const u8 reasons[]={255,254,0x30,0x26,0x27,0x2a,0,1};reason=reasons[variant%8];playing=variant&1;stalled=(variant>>2)&1;
 for(u16 i=0;i<sizeof ram;i++)ram[i]=(u8)(i*37+draw_case);
 W8(Difficulty,variant);W8(PlayerCount,variant&1);W8(PrevResetState,variant%5);W8(PrevSelectState,variant%3);
 for(u8 i=0;i<sizeof workspace;i++)workspace[i]=(u8)(i*13+draw_case);
 workspace[0]=variant&1;workspace[109]=variant%11;workspace[110]=variant%3+5;
 for(u8 i=0;i<16;i++)names[i]=(u8)(draw_case*7+i*17);
}
static void run(void){
 if(draw_case%3==0){if(reference)RefBoot(tile);else JoustFrontend_BootError(tile);}
 else if(draw_case%3==1){if(reference)RefDraw(tile);else JoustFrontend_Draw(tile);}
 else{if(reference)RefDraw(JoustPutBackgroundTile);else JoustNativeDrawFrontend();}
}
int main(void){
 for(draw_case=0;draw_case<1920;draw_case++){
  reset();reference=0;draw_marker=1;run();draw_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  memcpy(expected,ram,sizeof ram);saved_count=count;u8 sm=joust_frontend_mode,so=joust_title_option;
  reset();reference=1;draw_marker=3;run();draw_marker=4;
  if(draw_error || zero || saved_count!=count || sm!=joust_frontend_mode || so!=joust_title_option || memcmp(expected,ram,sizeof ram)){
   draw_error|=4;draw_result=0x5a;for(;;){}
  }
 }
 draw_result=0xa5;for(;;){}
}
