#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_cfg.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "lan_terminal.h"
#include "../../uzenet-common/lan_terminal.h"
Config g_cfg;
u8 esp_time_enabled;
char esp_wifi_ip[16]="192.168.1.42";
static u8 input[1024],peer[4]={192,168,1,2},payload[32],used,position,armed,approved,forwarded,supported,reset_count,choice;
static u16 tick;
static u8 hold_mode,pad_reads,raw_count;
static LtDecoder decoder;
static char screen[24][87];
static void inject(u8 type,u16 seq,const u8 *p,u8 n){u8 b[LT_WIRE],count=lt_encode(b,type,seq,p,n);assert((unsigned)used+count<sizeof input);memcpy(input+used,b,count);used+=count;}
u16 GetVsyncCounter(void){return tick;}
void WaitVsync(int n){tick+=n;if(n==30){armed=1;inject(LT_PEER,0,peer,4);}}
u16 InputPad(void){if(hold_mode&&armed&&!approved){pad_reads++;if(pad_reads<=2)return BTN_A;if(pad_reads==3)return 0;return BTN_A;}if(armed&&!approved&&position==used)return BTN_A;if(forwarded==2)return BTN_B;return 0;}
u16 InputChooseAB(void){return choice?BTN_A:BTN_B;}
void UiClear(void){memset(screen,0,sizeof screen);}
void UiPrint(u8 x,u8 y,const char *s){while(*s&&x<86)screen[y][x++]=*s++;}
void UiPrint_P(u8 x,u8 y,PGM_P s){UiPrint(x,y,s);}
void UiLogClear_P(PGM_P text){(void)text;}
void UiLogAdd_P(PGM_P text){(void)text;}
void UiLogWait(void){}
u8 EspAtEnsureCommandMode(void){return 1;}
u8 EspAtWifiConnected(void){return 1;}
u8 EspCoprocLanStart(u16 port){assert(port==8077);return supported;}
u8 EspAtRun_P(PGM_P text,u16 frames,EspAtResult *r){(void)frames;memset(r,0,sizeof *r);assert(!strstr(text,"AT+UN"));return 1;}
void EspHwResetNormal(void){reset_count++;}
void EspUartReopen(u32 baud){assert(baud==9600);}
void EspUartFlushRx(void){}
u8 EspUartDrain(u16 frames){(void)frames;return 1;}
s16 EspUartGet(void){return position<used?input[position++]:-1;}
void EspUartPut(u8 b){if(approved&&raw_count<32){assert(b==payload[raw_count++]);if(raw_count==32)forwarded++;return;}if(!lt_feed(&decoder,b))return;u8 *p=decoder.data;
 if(p[0]==LT_APPROVE){if(hold_mode)assert(pad_reads>=4);assert(p[3]==4&&!memcmp(p+4,peer,4));approved=1;inject(LT_INPUT,7,payload,32);inject(LT_OUTPUT,8,payload,32);}
 else if(p[0]==LT_INPUT||p[0]==LT_OUTPUT){assert(p[3]==32&&!memcmp(p+4,payload,32));assert(p[1]==(p[0]==LT_INPUT?7:8));forwarded++;}
 else assert(p[0]==LT_END);
}
int main(void){g_cfg.at_baud=9600;for(u8 i=0;i<32;i++)payload[i]=i*9;payload[1]=0x7e;payload[2]=0x7d;
 choice=0;LanTerminalRun();assert(!reset_count&&!armed);
 choice=1;supported=0;LanTerminalRun();assert(reset_count==1&&!armed);
 supported=1;tick=65520;LanTerminalRun();assert(reset_count==2&&approved&&forwarded==2);
 assert(strstr(screen[5]+4,"http://192.168.1.42:8077"));
 used=position=armed=approved=forwarded=raw_count=0;memset(&decoder,0,sizeof decoder);hold_mode=1;LanTerminalRun();assert(reset_count==3&&approved&&forwarded==2);
 puts("PASS: actual AVR helper, cancel/unsupported paths, local approval, literal binary TX and framed output over UART, timer wrap, held-Start approval rejection and local End reset");
}
