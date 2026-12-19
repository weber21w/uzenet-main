#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../esp_console.c"
u8 vram[86*24];
#include "console_spi_mock.h"
static u8 mode;
static unsigned written;
void EspModeSet(u8 value){mode=value;}
static char sent[8];
void EspUartPut(u8 c){sent[written%sizeof(sent)]=(char)c;written++;}
static void send_line(const char* text){
    char line[77];strcpy(line,text);u8 n=strlen(line),x=2,y=4;
    submit(line,&n,&x,&y,18);assert(!n && mode==ESP_MODE_UNKNOWN);
}
uint8_t PORTA=0x80,DDRA;
static int low_frames,escaping;
void WaitVsync(int n){assert(escaping || ((DDRA&_BV(PA7)) && !(PORTA&_BV(PA7))));low_frames+=n;}
static void bench_pulse(const char* text,int frames){
    unsigned before=written;low_frames=0;console_mode=ESP_MODE_AT;
    send_line(text);
    assert(low_frames==frames && !(DDRA&_BV(PA7)) && written==before && pending==2);
}
static void incoming(const char* text){while(*text)observe_mode(*text++);}
int main(void){
    assert(ConsoleHistoryInit());
    console_mode=ESP_MODE_AT;send_line("AT");assert(pending==1);
    incoming("\r\nOK\r\n");assert(mode==ESP_MODE_AT&&!pending);
    send_line("AT+CIPSEND");incoming("OK\r\n");assert(mode==ESP_MODE_AT&&pending==2);
    incoming(">");assert(mode==ESP_MODE_TUNNEL&&!pending);
    incoming("OK\r\n");assert(mode==ESP_MODE_TUNNEL);
    send_line("AT");incoming("OK\r\n");assert(mode==ESP_MODE_UNKNOWN);
    console_mode=ESP_MODE_AT;send_line("AT+INVALID");incoming("ERROR\r\n");assert(mode==ESP_MODE_AT);
    console_mode=ESP_MODE_AT;send_line("AT+RST ");incoming("OK\r\n");assert(mode==ESP_MODE_UNKNOWN&&!pending);
    console_mode=ESP_MODE_AT;send_line("AT+RESTORE");incoming("OK\r\n");assert(mode==ESP_MODE_UNKNOWN&&!pending);
    console_mode=ESP_MODE_AT;send_line("AT+UART_CUR=115200,8,1,0,0");incoming("OK\r\n");assert(mode==ESP_MODE_UNKNOWN&&!pending);
    console_mode=ESP_MODE_AT;send_line("AT+CIPSEND=10");incoming("OK\r\n>");assert(mode==ESP_MODE_AT&&!pending);
    console_mode=ESP_MODE_AT;send_line("AT+CIPSEND");incoming("ERROR\r\n>");assert(mode==ESP_MODE_AT&&!pending);
    assert(written);
    bench_pulse("!",15);bench_pulse("!60",4);bench_pulse("!450",27);bench_pulse("!0",15);bench_pulse("!9999",15);bench_pulse("!1",1);
    incoming("OK\r\n>");assert(mode==ESP_MODE_TUNNEL&&!pending);
    /* "+++" is the passthrough escape: exactly three bytes, no CR/LF, quiet
     * frames before and after, and the mode is no longer assumed. */
    escaping=1;written=0;low_frames=0;memset(sent,0,sizeof(sent));send_line("+++");escaping=0;
    assert(written==3 && !memcmp(sent,"+++",3) && low_frames==5 && !pending);
    puts("PASS: terminal AT replies, CIPSEND prompt, raw data, resets and baud changes do not invent confirmed modes; bench PA7 pulse stays local and releases GPIO0; +++ escape sent bare with guard time");
}
