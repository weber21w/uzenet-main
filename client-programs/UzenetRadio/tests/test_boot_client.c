#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../uzenet_boot_client.h"
static uint8_t rx[512],tx[1024]; static size_t rx_len,rx_pos,tx_len; static unsigned waits,flushes,reopens; static uint32_t last_baud;
static char line[96]; static unsigned llen; static int command_mode; static unsigned plus_run, raw_probe_len;
static unsigned drop_pings;
static int reject_fast, reject_resume;
static void reset_io(void){ rx_len=rx_pos=tx_len=waits=flushes=reopens=0; last_baud=0; llen=0; command_mode=0; plus_run=0; raw_probe_len=0; }
static void feed(const void*d,size_t n){ assert(rx_len+n<=sizeof(rx)); memcpy(rx+rx_len,d,n);rx_len+=n; }
static void feed_text(const char*s){feed(s,strlen(s));}
int16_t UzenetPlatformUartGet(void){return rx_pos<rx_len?rx[rx_pos++]:-1;}
void UzenetPlatformUartPut(uint8_t b){
    assert(tx_len<sizeof(tx));tx[tx_len++]=b;
    if(!command_mode){
        if(b=='+'){
            assert(waits >= 65u);
            if(++plus_run==3u){ command_mode=1; plus_run=0u; llen=0u; }
            return;
        }
        plus_run=0u;
        if(b==0x37 && raw_probe_len==0u){ if(drop_pings){--drop_pings;return;} uint8_t p=0x38; feed(&p,1); return; }
        /* The standard Room probe is 14 raw bytes after link readiness. */
        if(++raw_probe_len==14u){ static const uint8_t r[]={0x36,0x44,0x02}; feed(r,sizeof(r)); raw_probe_len=0u; }
        return;
    }
    if(llen<sizeof(line)-1) line[llen++]=(char)b;
    if(llen>=2 && line[llen-2]=='\r'&&line[llen-1]=='\n'){
        line[llen]=0;
        if(!strcmp(line,"AT\r\n")){ assert(waits>=130u); feed_text("OK\r\n"); }
        else if(!strncmp(line,"AT+UART_CUR=",12)) feed_text(reject_fast && strstr(line,"223460") ? "ERROR\r\n" : "OK\r\n");
        else if(!strcmp(line,"AT+CIPSEND\r\n") && reject_resume){feed_text("ERROR\r\n");}
        else if(!strcmp(line,"AT+CIPSEND\r\n")){feed_text("OK\r\n>");command_mode=0;raw_probe_len=0u;plus_run=0u;}
        llen=0;
    }
}
/* Deferred-link start pulses seen by the fake pin. */
static unsigned pulses; static int pin_low;
void UzenetPlatformLinkPin(uint8_t low){
    assert(low!=pin_low); pin_low=low;
    if(low) pulses++;
}
void UzenetPlatformUartReopen(uint32_t b){last_baud=b;reopens++;}
void UzenetPlatformUartFlushRx(void){rx_pos=rx_len;flushes++;}
void UzenetPlatformWaitFrame(void){waits++;}
int main(void){
    static const uint8_t rom[8]={'T','E','S','T','0','0','0','1'}; UzenetBootReply reply;
    reset_io(); UzenetBootOpenDefault(); assert(last_baud==9600UL&&reopens==1&&flushes==1);
    reset_io(); assert(UzenetBootWaitForLink(5)==UZENET_BOOT_OK); assert(tx_len==1&&tx[0]==0x37);
    reset_io();
    assert(UzenetBootIdentify(rom,0x1234,0x20,4,4,&reply)==UZENET_BOOT_OK);
    assert(reply.length==3&&reply.bytes[0]==0x36);
    assert(tx[0]==0x37); /* then 14 raw probe bytes */
    assert(tx_len==15&&tx[1]==0x20&&!memcmp(tx+2,rom,8));

    reset_io(); assert(UzenetBootRetriggerLink(4)==UZENET_BOOT_OK); assert(tx[0]==0x37);

    /* A working saved socket can be left in command mode by a prior tool.
     * Raw pings fail; resume must clear the partial AT line and enter CIPSEND. */
    reset_io(); command_mode=1;
    assert(UzenetBootWaitForLink(4)==UZENET_BOOT_NO_LINK);
    assert(UzenetBootResumeSavedLink(4,4)==UZENET_BOOT_OK);
    assert(!command_mode && last_baud==0 && reopens==0);
    assert(memmem(tx,tx_len,"AT+CIPSEND\r\n",12)!=NULL);
    assert(memmem(tx,tx_len,"UART",4)==NULL);
    reset_io();
    assert(UzenetBootResumeSavedLink(4,4)==UZENET_BOOT_OK);
    reset_io(); reject_resume=1;
    assert(UzenetBootResumeSavedLink(4,4)==UZENET_BOOT_BAUD_FAILED);
    assert(command_mode && tx[tx_len-1]=='\n');
    reject_resume=0;

    reset_io(); command_mode=0;
    assert(UzenetBootSetCurrentBaud(115200UL,3,90)==UZENET_BOOT_OK);
    assert(last_baud==115200UL&&reopens==1);
    /* +++ must appear before UART_CUR, and CIPSEND returns to raw mode; final ping proves link. */
    { const uint8_t plus[]={'+','+','+'}; void *p=memmem(tx,tx_len,plus,3); assert(p!=NULL); }
    { const char *cmd="AT+UART_CUR=115200,8,1,0,0\r\n"; assert(memmem(tx,tx_len,cmd,strlen(cmd))!=NULL); }
    { const char *cmd="AT+CIPSEND\r\n"; assert(memmem(tx,tx_len,cmd,strlen(cmd))!=NULL); }
    assert(tx[tx_len-1]==0x37);
    assert(waits>=130u); /* Full-second guards before and after +++. */
    assert(!pulses); /* a running link answers before any start pulse */
    reset_io(); drop_pings=2u;
    assert(UzenetBootSetCurrentBaud(115200UL,3,60)==UZENET_BOOT_OK);
    assert(waits>=225u && reopens==1u); /* Retry only link proof, not UART setup. */
    /* No pong in the 20-frame first window: one 12-frame PA7 start pulse. */
    assert(pulses==1u && !pin_low);
    reset_io(); drop_pings=10u; pulses=0u;
    assert(UzenetBootSetCurrentBaud(115200UL,3,60)==UZENET_BOOT_NO_LINK);
    assert(waits>=457u && reopens==1u);
    assert(pulses==2u && !pin_low); /* again every third window */
    puts("PASS: deferred-link start pulse after the first 20-frame window, every third window, released after 12 frames");
    drop_pings=0u;
    assert(UzenetBootSetCurrentBaud(0,1,1)==UZENET_BOOT_BAUD_FAILED);
    reset_io(); reject_fast=1;
    assert(UzenetBootSetCurrentBaud(223460UL,3,60)==UZENET_BOOT_BAUD_FAILED);
    assert(reopens==0 && !command_mode); /* Stay at old baud and resume TLS. */
    assert(UzenetBootSetCurrentBaud(115200UL,3,60)==UZENET_BOOT_OK);
    assert(last_baud==115200UL && reopens==1);
    reject_fast=0;
    puts("PASS: ESP-AT v2.3 saved-TLS raw boot probe + transparent baud transition");return 0;
}
