#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#include "joust_uzebox_input.h"
#include <string.h>
u8 ram[JOUST7800_RAM_SIZE],joust_frontend_mode,joust_title_option,joust_pressed[2],joust_buttons[2];
volatile u8 gate_result,gate_error,gate_marker;
volatile u16 gate_case;
static u8 actual[JOUST7800_RAM_SIZE],before[JOUST7800_RAM_SIZE],trace[20],saved_trace[20],count,variant,phase,playing;
extern bool RefGate(void);
static void event(u8 code){
 if(count>=sizeof trace){gate_error=1;return;}
 trace[count++]=code;ram[0]^=code*17;
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
/* Queries have no observable side effects, matching their production pure ABI. */
u8 JoustNet_Phase(void){return phase;}
bool JoustNet_Playing(void){return playing;}
void DisplayGameOptions(void){event(1);joust_frontend_mode=JTITLE;}
void JoustScoreEntryInput(u8 edge){event(2);ram[1]=edge;}
void JoustLocalScores_Load(void){event(3);W8(TimerHi,R8(TimerHi)+7);}
void JoustFrontend_StartDemo(void){event(4);joust_frontend_mode=JDEMO;}
void JoustNet_Start(void){event(5);joust_frontend_mode=JERROR;}
void JoustNet_Stop(void){event(6);}
void JoustNet_End(void){event(7);}
u16 JoustNet_Seed(void){event(8);return 0xa57b+gate_case;}
u8 JoustNet_Players(void){event(9);return variant&1;}
void ColdInit(void){event(10);memset(ram,0,sizeof ram);joust_frontend_mode=JTITLE;}
void StartNewGameFromMenu(void){event(11);joust_frontend_mode=JGAME;}
void JoustNet_Begin(void){event(12);}
void JoustFrontendEnterPlayer(u8 seat){event(13+seat);RP(P0Lives)[seat]=4;W8(PlayerCount,1);if(variant&2)joust_frontend_mode=JPAUSE;}
bool JoustFrontend_JoinPlayer2(void){event(15);if(variant&2){joust_frontend_mode=JWAIT;W8(TimerLo,R8(TimerLo)+3);}return variant&1;}
void JoustScores_Close(void){event(16);}
void JoustScores_Board(u8 board){event(17);ram[1]=board;}
static void reset_controls(void){
 memset(trace,0,sizeof trace);count=0;
 joust_frontend_mode=(gate_case>>8)%10;
 joust_title_option=(variant+(gate_case>>6))%3 | (gate_case&128);
 joust_pressed[0]=gate_case;joust_pressed[1]=(gate_case<<3)|(gate_case>>5);
 joust_buttons[0]=(gate_case*13)^variant;joust_buttons[1]=(gate_case*7)^variant;
 phase=variant==5?11:variant%3==0?3:0;playing=variant&1;
}
int main(void){
 for(gate_case=0;gate_case<16384;gate_case++){
  variant=(gate_case>>8)/10;
  for(u16 i=0;i<sizeof ram;i++)ram[i]=(u8)(i*37+gate_case);
  W8(TimerLo,gate_case);W8(GamePacingTimer,(u8)(gate_case-variant%4));
  W8(TimerHi,gate_case*7+variant);W8(DemoTimer,R8(TimerHi)+(variant&2));
  W8(MenuResetTimer,R8(TimerHi)+(variant&2));W8(MenuJoyDebounceTimer,gate_case);
  W8(TitleColorChangeCountdown,gate_case-variant);W8(TitleColorIndex,(gate_case&1)?0:gate_case);
  W8(GameActiveFlag,(variant&4)?1:0);W8(PlayerCount,variant&1);
  W8(P0Lives,variant&1?4:255);W8(P1Lives,variant&1?255:4);
  memcpy(before,ram,sizeof ram);reset_controls();gate_marker=1;
  u8 a=FrontendFrameGate();gate_marker=2;u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  memcpy(actual,ram,sizeof ram);memcpy(saved_trace,trace,sizeof trace);
  u8 sc=count,sm=joust_frontend_mode,so=joust_title_option,se0=joust_pressed[0],se1=joust_pressed[1];
  memcpy(ram,before,sizeof ram);reset_controls();gate_marker=3;
  u8 b=RefGate();gate_marker=4;
  if(zero || a!=b || sc!=count || sm!=joust_frontend_mode || so!=joust_title_option || se0!=joust_pressed[0] || se1!=joust_pressed[1] || memcmp(actual,ram,sizeof ram) || memcmp(saved_trace,trace,sizeof trace)){
   gate_error=2;gate_result=0x5a;for(;;){}
  }
 }
 gate_result=0xa5;for(;;){}
}
