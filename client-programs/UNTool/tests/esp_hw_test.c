#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_hw.h"
#include "esp_cfg.h"
#include "esp_at_cmd.h"
#include "ui_log.h"
#include <avr/io.h>
u8 PORTA,DDRA,PORTD,DDRD;
Config g_cfg;
static u8 phase,flash,success_at,calls,retrying,reset_frames,idle_calls,resets,dismissed;
static u8 last_error,verified_line,blocked_line,expected_line;
void EspAtForegroundIdle(void){idle_calls++;} static u16 choice; static u32 baud;
/* Every retry must repeat the full PD3/PA7 reset, not only resync. */
void UiLogClear_P(PGM_P p){if(!strncmp(p,"Retry: reset",12)){assert(phase==2);retrying=1;phase=reset_frames=0;}}
void UiLogDismiss(void){dismissed=1;}
void UiLogAdd_P(PGM_P p){if(strstr(p,"ROM verified"))verified_line=1;if(strstr(p,"flash blocked"))blocked_line=1;if(strstr(p,"Expected "))expected_line=1;}
void UiLogAdd(const char* p){assert(p);}
void EspUartResetRxCount(void){}
u32 EspUartRxCount(void){return 0;}
u16 InputChooseAB(void){return choice;}
void EspUartReopen(u32 b){baud=b;}
void WaitVsync(int n){
 assert(!(PORTA&_BV(PA7)) && !(PORTD&_BV(PD3)));
 assert((DDRA&0x7f)==0x55 && (DDRD&~_BV(PD3))==0x51);
 if(phase<2){
  assert(n==1);assert(!!(DDRA&_BV(PA7))==flash);
  assert(!!(DDRD&_BV(PD3))==(reset_frames<2));
  if(!reset_frames)resets++;
  if(++reset_frames==182)phase=2;
 }else assert(!(DDRA&_BV(PA7)) && !(DDRD&_BV(PD3)));
}
u8 EspRomSync(u32 b){assert(flash && b==115200 && baud==b); if(calls)assert(retrying);return ++calls>=success_at;}
u8 EspRomLastError(void){return last_error;}
u8 EspProbeAtBaudEscaped(u32 *b,EspProbeStatusFn status){assert(!flash && !status);*b=9600;if(calls)assert(retrying);return ++calls>=success_at;}
static void start(u8 mode,u8 success,u16 button){
 flash=mode;success_at=success;choice=button;phase=calls=retrying=reset_frames=idle_calls=resets=dismissed=0;
 last_error=0xff;verified_line=blocked_line=expected_line=0;
 PORTA=PORTD=0xff; DDRA=0xd5; DDRD=0x59;
}
int main(void){
 start(0,1,BTN_B);EspHwResetNormal();assert(phase==2 && !calls && idle_calls==182);
 assert(!(DDRA&_BV(PA7)) && !(DDRD&_BV(PD3)));

 start(1,1,BTN_B);assert(EspBootFlash());assert(phase==2 && calls==1&&verified_line);
 assert(PORTA==0x7f && PORTD==0xf7);
 start(0,1,BTN_B);assert(EspBootNormal());assert(g_cfg.at_baud==9600);
 start(0,2,BTN_A);assert(EspBootNormal());assert(calls==2&&resets==2&&!dismissed);
 start(0,3,BTN_B);assert(!EspBootNormal());assert(calls==1&&resets==1&&dismissed);
 start(1,2,BTN_A);assert(EspBootFlash());assert(calls==2&&resets==2);
 start(1,3,BTN_A);assert(EspBootFlash());assert(calls==3&&resets==3&&!dismissed);
 start(1,3,BTN_B);assert(!EspBootFlash());assert(calls==1&&resets==1&&dismissed);
 start(1,3,BTN_A);last_error=0xfc;assert(!EspBootFlash());
 assert(calls==1&&blocked_line&&expected_line&&!verified_line&&!retrying);
 puts("PASS: PA7/PD3 reset order, low/released outputs, preserved GPIO bits, ROM baud, normal boot, retry repeats the reset, cancel skips the extra wait");
}
