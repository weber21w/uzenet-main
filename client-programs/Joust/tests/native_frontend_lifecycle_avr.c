#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#include <string.h>
u8 ram[JOUST7800_RAM_SIZE],joust_frontend_mode,joust_title_option,joust_pressed[2],joust_buttons[2];
volatile u8 life_result,life_error,life_marker;
volatile u16 life_case;
static u8 actual[JOUST7800_RAM_SIZE],before[JOUST7800_RAM_SIZE],trace[32],saved_trace[32],count,variant,phase,playing;
extern u8 JoustFrontendRecordScore(u8),RefRecord(u8);
extern void JoustFrontendEnterPlayer(u8),RefEnter(u8),RefClear(void),RefOptions(void),RefAttract(void),RefNew(void),RefDemo(void);
extern bool RefJoin(void);
static void event(u8 code){
 if(count>=sizeof trace){life_error=1;return;}
 trace[count++]=code;ram[0]^=code*17;
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u8 JoustNet_Phase(void){return phase;}
bool JoustNet_Playing(void){return playing;}
void JoustScores_Observe(void){event(1);if(variant&8){W8(DemoMode,1);joust_frontend_mode=JERROR;}}
u8 JoustLocalScores_Record(u8 seats){event(2);ram[2]=seats;W8(TimerHi,R8(TimerHi)+7);joust_title_option^=128;return (variant>>1)&3;}
void JoustScoreNextInitials(void){event(3);joust_frontend_mode=JENTRY;}
void InitializeNewGame(void){event(4);W8(TimerLo,R8(TimerLo)+3);W8(TimerHi,R8(TimerHi)+2);}
void JoustScores_LocalBegin(void){event(5);ram[3]=joust_frontend_mode;}
void SpawnNewBird(u8 seat){event(6);ram[3]=seat;RP(P0FireDebounce)[seat]=0x5a;}
void UpdateScoreDisplay(void){event(7);}
void UpdatePlayerLivesDisplayed(void){event(8);}
void JoustNet_End(void){event(9);phase=0;playing=0;}
static void reset_controls(void){
 memset(trace,0,sizeof trace);count=0;
 joust_frontend_mode=variant%10;joust_title_option=(u8)(life_case*13);
 joust_pressed[0]=life_case;joust_pressed[1]=(u8)(life_case*7);
 phase=(variant&2)?15:0;playing=variant&1;
}
static u8 run(u8 ref){
 u8 arg=(life_case>>3)&1;
 switch(life_case&7){
  case 0:return ref?RefRecord((life_case>>3)&3):JoustFrontendRecordScore((life_case>>3)&3);
  case 1:if(ref)RefClear();else ClearScores();break;
  case 2:if(ref)RefOptions();else DisplayGameOptions();break;
  case 3:if(ref)RefAttract();else AttractModeMain();break;
  case 4:if(ref)RefNew();else StartNewGameFromMenu();break;
  case 5:if(ref)RefDemo();else StartGameInDemoMode();break;
  case 6:if(ref)RefEnter(arg);else JoustFrontendEnterPlayer(arg);break;
  case 7:return ref?RefJoin():JoustFrontend_JoinPlayer2();
 }
 return 0;
}
int main(void){
 for(life_case=0;life_case<8192;life_case++){
  variant=life_case>>4;
  for(u16 i=0;i<sizeof ram;i++)ram[i]=(u8)(i*37+life_case);
  W8(DemoMode,(variant>>2)&1);W8(PlayerCount,(variant>>3)&1);
  W8(GameActiveFlag,(variant>>4)&1);W8(P0Lives,(variant>>5)&1?255:4);
  W8(MenuResetTimer,life_case);W8(MenuSelectDebounceTimer,life_case>>5);
  memcpy(before,ram,sizeof ram);reset_controls();life_marker=1;
  u8 a=run(0);life_marker=2;u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  memcpy(actual,ram,sizeof ram);memcpy(saved_trace,trace,sizeof trace);
  u8 sc=count,sm=joust_frontend_mode,so=joust_title_option,se0=joust_pressed[0],se1=joust_pressed[1],sp=phase,splay=playing;
  memcpy(ram,before,sizeof ram);reset_controls();life_marker=3;
  u8 b=run(1);life_marker=4;
  if(zero || a!=b || sc!=count || sm!=joust_frontend_mode || so!=joust_title_option || se0!=joust_pressed[0] || se1!=joust_pressed[1] || sp!=phase || splay!=playing || memcmp(actual,ram,sizeof ram) || memcmp(saved_trace,trace,sizeof trace)){
   life_error=2;life_result=0x5a;for(;;){}
  }
 }
 life_result=0xa5;for(;;){}
}
