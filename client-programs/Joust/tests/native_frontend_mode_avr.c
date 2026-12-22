#include "joust_frontend.h"
volatile u8 mode_result,mode_error,mode_marker,mode_raw,mode_high,mode_zero;
volatile u32 mode_case;
u8 joust_frontend_mode;
extern bool FrontendIsGameMode(void),RefMode(void);
extern void ModeInvoke(bool (*)(void));
__asm__(".section .text.ModeInvoke,\"ax\",@progbits\n.global ModeInvoke\n.type ModeInvoke,@function\nModeInvoke:\nmovw r30,r24\nicall\nsts mode_raw,r24\nsts mode_high,r25\nsts mode_zero,r1\nret\n.size ModeInvoke,.-ModeInvoke\n");
int main(void){
 for(u16 mode=0;mode<256;mode++){
  joust_frontend_mode=mode;mode_marker=1;ModeInvoke(FrontendIsGameMode);mode_marker=2;
  u8 actual=mode_raw;if(mode_zero || mode_high || actual>1 || joust_frontend_mode!=mode)mode_error=1;
  mode_marker=3;ModeInvoke(RefMode);mode_marker=4;
  if(mode_zero || actual!=mode_raw || joust_frontend_mode!=mode || actual!=(mode==JGAME || mode==JPAUSE || mode==JDEMO))mode_error=2;
  mode_case++;if(mode_error){mode_result=0x5a;for(;;){}}
 }
 mode_result=0xa5;for(;;){}
}
