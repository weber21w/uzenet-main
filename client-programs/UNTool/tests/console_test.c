#include <avr/io.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "esp_console.h"
#include "ui_layout.h"
#include "input_keyboard.h"
#include "esp_at_cmd.h"
#include "esp_cfg.h"
Config g_cfg;
u8 vram[86*24];
#include "console_spi_mock.h"
static struct {u16 pad;u8 key;} events[128];
static unsigned count,polls,rx,txlen,ended,reopens,probes,check_at;
static u8 tx[128],auto_ok=1;static u32 auto_rate=9600;
static const char* expected;static u8 expected_row;
static void event(u16 pad,u8 key){assert(count<128);events[count].pad=pad;events[count++].key=key;}
u16 InputPad(void){
 assert(polls<count);
 if(polls==check_at){
  assert(!txlen);assert(!memcmp(vram+expected_row*86+UI_ORIGIN_X+4,expected,strlen(expected)));
 }
 return events[polls++].pad;
}
u16 GetVsyncCounter(void){return polls;}
char InputTextKeyAt(u8 idx,u8 upper){(void)upper;return '0'+idx;}
void InputTextKeyboardMove(u16 p,u8* x,u8* y){(void)y;if(p&BTN_RIGHT)++*x;if((p&BTN_LEFT)&&*x)--*x;}
void InputTextConsoleKeyboard(u8 x,u8 y,u8 upper,u8 blink){(void)x;(void)y;(void)upper;(void)blink;}
void InputKeyboardBegin(void){}
void InputKeyboardEnd(void){for(u8 i=0;i<14;i++)ConsoleHistoryRender(18);ended++;}
void UiLogAdd_P(PGM_P s){(void)s;}
void UiLogWait(void){}
u8 InputKeyboardGet(u8 port){return port?0:events[polls-1].key;}
u8 EspProbeAtBaudEscaped(u32* found,EspProbeStatusFn status){assert(status);probes++;*found=auto_rate;return auto_ok;}
void EspUartReopen(u32 b){assert(b==9600||b==19200||b==38400||b==57600||b==74880||b==115200||b==223460);reopens++;}
s16 EspUartGet(void){return rx++<200?'X':-1;}
void EspUartPut(u8 c){assert(txlen<sizeof(tx));tx[txlen++]=c;}
void UiClear(void){memset(vram,' ',sizeof(vram));}
void UiPrint(u8 x,u8 y,const char*s){assert(x<86&&y<24);while(*s&&x<UI_TEXT_WIDTH)vram[y*86+UI_ORIGIN_X+x++]=*s++;}
void UiPrint_P(u8 x,u8 y,PGM_P s){UiPrint(x,y,s);}
uint8_t PORTA,DDRA;static unsigned low;
void WaitVsync(int n){assert((DDRA&_BV(PA7))&&!(PORTA&_BV(PA7)));low+=n;}
static void reset(void){
 memset(events,0,sizeof(events));count=polls=rx=txlen=ended=reopens=probes=0;
 check_at=999;auto_ok=1;auto_rate=9600;g_cfg.at_baud=9600;event(0,0);
}
static void run(const char* sent){EspConsole();assert(ended==1&&probes==1);assert(txlen==strlen(sent)&&!memcmp(tx,sent,txlen));}
int main(void){
 reset();event(0,134);event(0,135);event(0,136);event(0,27);run("");
 reset();event(0,'A');event(0,'X');event(0,8);event(0,'T');event(0,13);event(0,27);
 check_at=5;expected="AT";expected_row=20;run("AT\r\n");
 unsigned shown=0;for(unsigned i=0;i<sizeof(vram)-4;i++)if(!memcmp(vram+i,"> AT",4))shown++;assert(shown);
 reset();event(BTN_START,0);event(BTN_A,0);event(BTN_A,0);event(BTN_RIGHT,0);event(BTN_A,0);
 event(BTN_SR,0);event(BTN_X,0);event(BTN_A,0);event(BTN_Y,0);event(BTN_B,0);
 check_at=9;expected="1 2";expected_row=12;run("1 2\r\n");assert(vram[12*86+UI_ORIGIN_X+4]==' ');
 reset();for(unsigned i=0;i<90;i++)event(0,'A');event(0,13);event(0,27);
 EspConsole();assert(txlen==78);for(unsigned i=0;i<76;i++)assert(tx[i]=='A');assert(tx[76]=='\r'&&tx[77]=='\n');
 reset();auto_rate=115200;
 for(unsigned i=0;i<7;i++){event(BTN_SELECT,0);event(0,0);}event(BTN_B,0);
 run("");assert(reopens==8&&g_cfg.at_baud==115200);
 reset();auto_ok=0;g_cfg.at_baud=460800;events[0].pad=BTN_B;
 event(BTN_B,0);event(0,0);event(BTN_B,0);run("");assert(polls==4&&g_cfg.at_baud==9600);
 reset();low=0;event(0,'!');event(0,'2');event(0,'0');event(0,'0');event(0,13);event(0,27);
 run("");assert(low==12&&!(DDRA&_BV(PA7)));
 puts("PASS: visible drafts, no TX before submit, deletion/held keys, physical/virtual CRLF, bounded lines, local bench PA7 pulse, auto detection/fallback, safe baud cycle, RX and exit");
}
