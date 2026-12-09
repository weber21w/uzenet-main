#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../esp_console.c"
u8 vram[86*24];
#include "console_spi_mock.h"
static u8 mode;
static unsigned written;
void EspModeSet(u8 value){mode=value;}
void EspUartPut(u8 c){(void)c;written++;}
static void send_line(const char* text){
    char line[77];strcpy(line,text);u8 n=strlen(line),x=2,y=4;
    submit(line,&n,&x,&y,18);assert(!n && mode==ESP_MODE_UNKNOWN);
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
    puts("PASS: terminal AT replies, CIPSEND prompt, raw data, resets and baud changes do not invent confirmed modes");
}
