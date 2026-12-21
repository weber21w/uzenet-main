#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "esp_mode.h"
static u8 mode;
void EspModeSet(u8 state){mode=state;}
static u32 rate,module;static unsigned opens,escapes,commands,quiet,status_calls;
static u8 escaped,cancel;static const char* reply;
void EspUartReopen(u32 b){assert(b==9600||b==19200||b==38400||b==57600||b==74880||b==115200||b==223460);rate=b;opens++;escaped=0;quiet=0;reply="";}
void WaitVsync(int n){quiet+=n;}
u16 ReadJoypad(u8 port){(void)port;return cancel?BTN_B:0;}
void EspUartFlushRx(void){reply="";}
u8 EspUartDrain(u16 frames){assert(frames==30);return 1;}
void EspUartWrite_P(PGM_P text){
 if(!strcmp(text,"+++")){assert(quiet>=2);escaped=1;escapes++;quiet=0;return;}
 assert(!strcmp(text,"AT\r\n"));assert(escaped&&quiet>=62);commands++;
 reply=rate==module?"OK\r\n":"";
}
s16 EspUartGet(void){return *reply?(u8)*reply++:-1;}
static u8 status(u32 b,u8 a,u8 all,const char* line,u16 rx){(void)b;(void)a;(void)all;(void)line;(void)rx;status_calls++;return !cancel;}
static void reset(u32 b){opens=escapes=commands=quiet=status_calls=0;escaped=cancel=0;module=b;reply="";}
int main(void){
 u32 found=123;
 reset(9600);assert(EspProbeAtBaudEscaped(&found,status));assert(found==9600&&opens==1&&escapes==1&&commands==1&&status_calls);assert(!EspProbeWasCancelled());
 assert(mode==ESP_MODE_AT);
 reset(115200);assert(EspProbeAtBaudEscaped(&found,status));assert(found==115200&&opens==2&&escapes==2&&commands==4);
 reset(223460);assert(EspProbeAtBaudEscaped(&found,status));assert(found==223460&&opens==7&&escapes==7);
 reset(460800);found=123;assert(!EspProbeAtBaudEscaped(&found,status));assert(opens==7&&escapes==7&&commands==21&&found==123);
 reset(9600);cancel=1;assert(!EspProbeAtBaudEscaped(&found,status));assert(EspProbeWasCancelled()&&!commands&&!escapes);
 puts("PASS: console AT detection escapes each baud first, observes guards, supports Radio 223460 and excludes 460800, preserves output on failure and cancels before transmission");
}
