#include "esp_console.h"
#include "console_history.h"
#include "input_keyboard.h"
#include "input_text.h"
#include "platform_uart.h"
#include "esp_at_cmd.h"
#include "esp_cfg.h"
#include "ui_log.h"
#include "esp_mode.h"
#include "vsync_ticks.h"
#include <avr/io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern u8 vram[];
/* Two RX slots per scanline support Radio's live rate; 460800 exceeds that budget. */
static const u32 rates[] PROGMEM={9600,19200,38400,57600,74880,115200,223460};
#define LINE_MAX 76
static u8 console_mode,pending,reply_len;
static char mode_reply[8];

static void observe_mode(u8 c){
    if(!pending)return;
    if(c=='>' && pending==2){
        console_mode=ESP_MODE_TUNNEL;ESP_MODE(console_mode);pending=0;
    }else if(c=='\n'){
        mode_reply[reply_len]=0;
        if(!strcmp_P(mode_reply,PSTR("OK")) || !strcmp_P(mode_reply,PSTR("ERROR"))){
            console_mode=ESP_MODE_AT;ESP_MODE(console_mode);
            if(pending!=2 || mode_reply[0]!='O')pending=0;
        }
        reply_len=0;
    }else if(c!='\r' && reply_len<sizeof(mode_reply)-1)mode_reply[reply_len++]=c;
}

static void receive(u8 c,u8* x,u8* y,u8 bottom){
    (void)y;(void)bottom;
    ConsoleHistoryPut(c);
    if(c=='\n')*x=2;else if(c!='\r')*x=*x>=78?3:*x+1;
}
static void baud(u8 reopen,u8 detected){
    char text[48]; if(reopen) EspUartReopen(g_cfg.at_baud);
    sprintf_P(text,PSTR("UART %-6lu 8N1  %s       "),(unsigned long)g_cfg.at_baud,
        detected?"auto baud":"manual baud");
    UiPrint(2,1,text);
}
static u8 detect_status(u32 rate,u8 attempt,u8 attempts,const char* sample,u16 rx){
    (void)attempt;(void)attempts;(void)sample;(void)rx;
    char text[40];
    sprintf_P(text,PSTR("Trying %-6lu baud  %c"),(unsigned long)rate,
        pgm_read_byte(PSTR("|/-\\")+((GetVsyncCounter()/15)&3)));
    UiPrint(2,5,text);
    return !(InputPad()&BTN_B);
}
static void append(char* line,u8* len,u8 c){
    if(*len<LINE_MAX){ line[(*len)++]=c; line[*len]=0; }
}
/* Bench: "!" or "!<ms>" drives ESP GPIO0 (PA7) low locally; nothing is sent.
 * The default 250 ms is the deferred saved-link start pulse (150..400 ms). */
static void __attribute__((noinline)) pulse(const char* arg,u8* x,u8* y,u8 bottom){
    u16 ms=*arg?(u16)strtoul(arg,NULL,10):250;
    if(!ms || ms>2000) ms=250;
    u8 frames=(u8)((ms*3+25)/50); /* 60 Hz frames, rounded */
    if(!frames) frames=1;
    char text[32];
    sprintf_P(text,PSTR("\n[PA7 low %u frames ~%u ms]\n"),frames,(unsigned)(frames*50/3));
    for(char* c=text;*c;c++) receive((u8)*c,x,y,bottom);
    PORTA&=~_BV(PA7); DDRA|=_BV(PA7);
    WaitVsync(frames);
    DDRA&=~_BV(PA7);
    /* A started link prints ">"; mark tunnel mode when it arrives. */
    console_mode=ESP_MODE_UNKNOWN; ESP_MODE(console_mode); pending=2; reply_len=0;
}
/* Use alignment padding ahead of Mode 80's video tables in the helper. */
/* "+++" alone leaves passthrough. ESP-AT wants the three bytes with no CR/LF
 * and at least 20 ms of UART silence before and after; send AT 1 s later. */
static void __attribute__((noinline)) escape(u8* x,u8* y,u8 bottom){
    WaitVsync(2);
    EspUartPut('+');EspUartPut('+');EspUartPut('+');
    WaitVsync(3);
    for(PGM_P c=PSTR("\n[+++ sent: wait 1 s, then AT]\n");pgm_read_byte(c);c++)receive(pgm_read_byte(c),x,y,bottom);
    console_mode=ESP_MODE_UNKNOWN;ESP_MODE(console_mode);pending=0;reply_len=0;
}
static void __attribute__((noinline,section(".text"))) submit(char* line,u8* len,u8* x,u8* y,u8 bottom){
    ConsoleHistoryLive();
    if(line[0]=='!'){pulse(line+1,x,y,bottom);*len=0;line[0]=0;return;}
    if(!strcmp_P(line,PSTR("+++"))){escape(x,y,bottom);*len=0;line[0]=0;return;}
    pending=console_mode==ESP_MODE_AT && !strncmp_P(line,PSTR("AT"),2) &&
        strncmp_P(line,PSTR("AT+RST"),6) && strncmp_P(line,PSTR("AT+RESTORE"),10) &&
        strncmp_P(line,PSTR("AT+UART"),7);
    if(pending && !strcmp_P(line,PSTR("AT+CIPSEND")))pending=2;
    reply_len=0;console_mode=ESP_MODE_UNKNOWN;
    ESP_MODE(ESP_MODE_UNKNOWN);
    /* Show a TX record even with ATE0, independently of the ESP's RX echo. */
    if(*x!=2) receive('\n',x,y,bottom);
    receive('>',x,y,bottom);receive(' ',x,y,bottom);
    for(u8 i=0;i<*len;i++){receive(line[i],x,y,bottom);EspUartPut(line[i]);}
    EspUartPut('\r');EspUartPut('\n');receive('\n',x,y,bottom);
    *len=0;line[0]=0;
}
void __attribute__((noinline)) EspConsole(void){
    char line[LINE_MAX+1]="";
    u8 len=0,x=2,y=4,rate=0,cx=1,cy=0,keys=0;
    /* AT commands are upper case: start in CAPS and keep the choice. */
    static u8 upper=INPUT_TEXT_CAPS;
    u16 drawn=0;
    UiClear();
    for(u8 n=0;n<sizeof(rates)/sizeof(rates[0]);n++)
        if(pgm_read_dword(rates+n)==g_cfg.at_baud) rate=n;
    g_cfg.at_baud=pgm_read_dword(rates+rate);
    UI_PRINT(2,2,"Detect AT baud (no reset)");
    UI_PRINT(2,8,"(B) skip; keep current baud");
    u32 found;
    u8 detected=EspProbeAtBaudEscaped(&found,detect_status);
    if(detected) g_cfg.at_baud=found;
    for(u8 n=0;n<sizeof(rates)/sizeof(rates[0]);n++)
        if(pgm_read_dword(rates+n)==g_cfg.at_baud) rate=n;
    UiClear();baud(1,detected);
    console_mode=detected?ESP_MODE_AT:ESP_MODE_UNKNOWN;pending=reply_len=0;
    ESP_MODE(console_mode);
    UI_PRINT(2,2,"Y/Enter send; PgUp/PgDn scroll; End live");
    UI_PRINT(2,22,"(B)[Esc] return  (Select) baud  (Start) keyboard");
    if(!ConsoleHistoryInit()){UI_LOG_ADD("SPI RAM unavailable");UiLogWait();return;}
    UI_PRINT(2,19,"Keyboard off: L/R scroll, X live");
    InputKeyboardBegin();
    u16 previous=InputPad();
    for(;;){
        u8 bottom=keys?11:18;
        /* Bound each batch so continuous RX cannot starve input or redraw. */
        for(u8 n=0;n<64;n++){
            s16 c=EspUartGet();
            if(c<0) break;
            observe_mode((u8)c);
            receive((u8)c,&x,&y,bottom);
        }
        u16 pad=InputPad(),pressed=pad&~previous;
        previous=pad;
        if(pressed&BTN_B) break;
        if(pressed&BTN_START){
            keys^=1; x=2;y=4;UiClear();
            UI_PRINT(2,2,"Y/Enter send; PgUp/PgDn scroll; End live");
            UI_PRINT(2,22,"(B)[Esc] return  (Select) baud  (Start) keyboard");
            baud(0,detected);
            if(keys) UI_PRINT(2,20,"(A)add (X)space (Y)send (L)case (R)delete");
            drawn=0xffff;
        }
        bottom=keys?11:18;
        if(keys){
            InputTextKeyboardMove(pressed,&cx,&cy);
            /* CAPS, then SHIFT (symbols), then lower case. */
            if(pressed&BTN_SL) upper=upper==INPUT_TEXT_CAPS?1:upper?0:INPUT_TEXT_CAPS;
            if(pressed&BTN_A) append(line,&len,InputTextKeyAt(cy*INPUT_TEXT_KEYBOARD_COLS+cx,upper));
            if(pressed&BTN_X) append(line,&len,' ');
            if((pressed&BTN_SR)&&len) line[--len]=0;
            if(pressed&BTN_Y) submit(line,&len,&x,&y,bottom);
            /* Redraw only on a change: a full redraw every frame made
             * SPACE flicker when it ran past the frame. */
            u8 blink=(u8)(VsyncTicks()%20);
            u16 look=cx|(u16)cy<<4|(u16)upper<<7|(blink>=10?0x200:0);
            if(look!=drawn){InputTextConsoleKeyboard(cx,cy,upper,blink);drawn=look;}
        }
        if(!keys){
            if(pressed&BTN_SL)ConsoleHistoryScroll(13,bottom);
            if(pressed&BTN_SR)ConsoleHistoryScroll(-13,bottom);
            if(pressed&BTN_X)ConsoleHistoryLive();
            UI_PRINT(2,19,"Keyboard off: L/R scroll, X live");
        }
        if(pressed&BTN_SELECT){
            rate=(rate+1)%(sizeof(rates)/sizeof(rates[0]));
            g_cfg.at_baud=pgm_read_dword(rates+rate);detected=0;
            console_mode=ESP_MODE_UNKNOWN;pending=0;
            baud(1,detected);
        }
        for(u8 port=0;port<2;port++){
            u8 c=InputKeyboardGet(port);
            if(c==27) goto done;
            if(c==134)ConsoleHistoryScroll(bottom-5,bottom);
            else if(c==135)ConsoleHistoryScroll(5-bottom,bottom);
            else if(c==136)ConsoleHistoryLive();
            else if(c==13) submit(line,&len,&x,&y,bottom);
            else if(c==8){if(len) line[--len]=0;}
            else if(c>=32 && c<=126) append(line,&len,c);
            else if(c){
                console_mode=ESP_MODE_UNKNOWN;pending=0;ESP_MODE(console_mode);
                EspUartPut(c); /* Other keyboard control bytes stay raw. */
            }
        }
        static u16 rendered;
        u16 now=GetVsyncCounter();
        if(now!=rendered){ConsoleHistoryRender(bottom);rendered=now;}
        u8 row=keys?12:20;
        UI_PRINT(2,row,"> ");
        u8 width=UI_TEXT_WIDTH-4,start=len>width?len-width:0;
        for(u8 n=0;n<width;n++)
            vram[(u16)row*SCREEN_TILES_H+UI_ORIGIN_X+4+n]=n+start<len?line[n+start]:' ';
    }
done:
    InputKeyboardEnd();
}
