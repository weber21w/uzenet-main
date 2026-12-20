#include <avr/io.h>
#include <string.h>
#include <stdio.h>
#include "link.h"
#include "uart.h"
#include "protocol.h"
#include "terminal.h"
#include "memory.h"
#include "desktop.h"
#include "stream.h"
#if UOS_GUI
#include "shell.h"
#include "radio.h"
#endif
/* Exact AVR divider, ~224 kbaud. Higher 298295 baud (UBRR=11,U2X) is opt-in
 * until physical reception, including serration transitions, is validated. */
#ifndef UOS_REMOTE_BAUD
#define UOS_REMOTE_BAUD 223722UL
#endif
#define STR1(x) #x
#define STR(x) STR1(x)
enum { RESET=0,PING,PROBE,QUIET,ESCAPE,BAUD,VERIFY,MAC,STREAM,HELLO,ONLINE,FAILED,READY };
static uint8_t state,position,queued_key,ok_state,attempt;
static uint16_t ticks,since,retry;
static uint16_t pong_at;
static uint8_t mac_count,mac_half,mac_quote;
uint16_t uos_link_recoveries;
uint8_t uos_link_failure_state,uos_link_failure_uart,uos_link_failure_reason;
uint8_t uos_probe_trace[12],uos_probe_count;
static const uint8_t probe[]={0x20,'U','N','O','S','0','0','0','1',0x26,0,0,0x35,0};
static void send_bytes(const uint8_t *p,uint8_t n){while(n--)UosUartWrite(*p++);}
static void send_text(const char *s){send_bytes((const uint8_t*)s,(uint8_t)strlen(s));}
static void enter(uint8_t s){state=s;since=ticks;position=ok_state=0;}
static void failure(void){
    ++uos_link_recoveries;uos_link_failure_state=state;uos_link_failure_uart=uos_uart_faults;
    enter(FAILED);
    UosTerminalStatus("CONNECTION LOST - RETRYING UZENET");
}
void UosLinkInit(void){
    ticks=0;attempt=0;queued_key=0;
    memset(&uos_remote,0,sizeof(uos_remote));
    /* PD3 is the ESP reset line, driven low then released (never driven high).
     * This restores the provisioned default baud without writing UART_DEF. */
    UCSR0B=0;PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);enter(RESET);
}
uint8_t UosLinkOnline(void){return state==ONLINE;}
uint8_t UosLinkNeedsPump(void){return state==HELLO || state==ONLINE || state==READY;}
uint8_t UosLinkStatus(void){return state==FAILED?2:state==HELLO?3:(state==ONLINE || state==READY)?1:0;}
static uint8_t online_byte(uint8_t b){
    uint8_t kind=UosRemoteReceive(b);
    if(kind==UOS_REPLY_SESSION){
#if UOS_GUI
        UosStreamReset();
        if(uos_remote.request[3]==UosDesktopHello())UosShellSession();
#endif
        enter(ONLINE);attempt=0;
    }else if(kind==UOS_REPLY_ROW)UosTerminalRow(uos_remote.reply[8],uos_remote.reply+9);
    else if(kind==UOS_REPLY_HISTORY)UosTerminalHistory(uos_remote.reply+9);
#if UOS_GUI
    else if(kind==UOS_REPLY_STREAM){
        UosShellRemoteBegin();
        if(!UosStreamReceive(uos_remote.reply,uos_remote.parse_len)){uos_link_failure_reason=2;failure();return kind;}
    }
#endif
    else if(kind==UOS_REPLY_ERROR){
        uos_link_failure_reason=(uint8_t)(0x80u|uos_remote.reply[8]);
#if UOS_GUI
        /* An unavailable application must not reset the saved transport or
         * replace the local desktop with a connection-error screen. */
        UosShellRemoteError();uos_remote.session=0;
        enter(READY);pong_at=retry=ticks;
#else
        uos_remote.session=0;failure();
        if(uos_remote.reply[8]==5)UosTerminalStatus("REMOTE DESKTOP SERVICE NOT ENABLED");
        else if(uos_remote.reply[8]==6)UosTerminalStatus("REMOTE DESKTOP SESSION STOPPED");
#endif
    }
    if(kind && kind!=UOS_REPLY_STREAM)retry=ticks;
    return kind;
}
void UosLinkPump(void){
#if UOS_GUI
    uint8_t b;
    if(!UosLinkNeedsPump())return;
    if(uos_uart_faults){uos_link_failure_reason=1;failure();return;}
    while(UosUartRead(&b)){
        if(state==READY && !uos_remote.parse_state && b==0x38){pong_at=ticks;continue;}
        online_byte(b);
        if(!UosLinkNeedsPump())return;
    }
    UosRemoteTransmit();
#endif
}
void UosLinkService(uint8_t key){
    uint8_t b,budget=128,got_ok=0;
    ++ticks;
    if(key && !queued_key && state==ONLINE)queued_key=key;
    if(state==RESET){
        if((uint16_t)(ticks-since)<3)return;
        /* Release reset before enabling the weak input pull-up: PD3 is never
         * driven high. This also works with older ESP emulation that observes
         * PORTD rather than the board's external pull-up on a DDR change. */
        DDRD&=(uint8_t)~_BV(PD3);PORTD|=_BV(PD3);
        UosUartInit(9600);enter(PING);retry=ticks-60u;
    }
    if(uos_uart_faults && state>=HELLO && state<=ONLINE){uos_link_failure_reason=1;failure();return;}
    while(budget-- && UosUartRead(&b)){
        if(state==PING){
            if(b==0x38){send_bytes(probe,sizeof probe);enter(PROBE);}
        }else if(state==PROBE){
            if(uos_probe_count<12)uos_probe_trace[uos_probe_count++]=b;
            if(position || b==0x36){if(++position==10)enter(QUIET);}
        }else if(state==MAC){
            if(b=='"'){
                if(!mac_quote){mac_quote=1;mac_count=mac_half=0;}
                else mac_quote=0;
            }else if(mac_quote && b!=':'){
                uint8_t v;
                if(b>='0' && b<='9')v=b-'0';
                else if(b>='a' && b<='f')v=b-'a'+10;
                else if(b>='A' && b<='F')v=b-'A'+10;
                else {mac_quote=0;mac_count=0;continue;}
                if(mac_count<6){
                    if(!mac_half){uos_remote.device[mac_count]=(uint8_t)(v<<4);mac_half=1;}
                    else{uos_remote.device[mac_count++]|=v;mac_half=0;}
                }
            }
            if(b=="OK\r\n"[ok_state]){if(++ok_state==4){got_ok=1;ok_state=0;}}
            else ok_state=(uint8_t)(b=='O');
        }else if(state==VERIFY || state==STREAM){
            if(b=="OK\r\n"[ok_state]){if(++ok_state==4){got_ok=1;ok_state=0;}}
            else ok_state=(uint8_t)(b=='O');
            /* CIPSEND returns '>' after OK. */
            if(state==STREAM && b=='>')got_ok=1;
        }else if(state==HELLO || state==ONLINE || state==READY){
            if(state==READY && !uos_remote.parse_state && b==0x38){pong_at=ticks;continue;}
            online_byte(b);if(state==FAILED)return;
        }
    }
#if UOS_GUI
    /* Finish one complete Radio frame before starting another GUI RPC. The
     * shared bounded TX buffer cannot interleave the two tunnel records. */
    /* A GUI HELLO switches apps on the same established Room connection.
     * Keep background Radio alive across that application handshake. */
    if(UosRadioService(UosLinkNeedsPump()))return;
#endif
    switch(state){
    case PING:
        if((uint16_t)(ticks-retry)>=60){UosUartWrite(0x37);retry=ticks;}
        if((uint16_t)(ticks-since)>1800)failure();
        break;
    case PROBE:if((uint16_t)(ticks-since)>120)failure();break;
    case QUIET:
        if((uint16_t)(ticks-since)>=90){send_text("+++");enter(ESCAPE);}
        break;
    case ESCAPE:
        if((uint16_t)(ticks-since)>=90){
            /* No UL suffix in the AT decimal string. */
            char command[40];
            sprintf(command,"AT+UART_CUR=%lu,8,1,0,0\r\n",(unsigned long)UOS_REMOTE_BAUD);
            send_text(command);enter(BAUD);
        }
        break;
    case BAUD:
        if((uint16_t)(ticks-since)>=12){
            UosUartInit(UOS_REMOTE_BAUD);send_text("AT\r\n");enter(VERIFY);
        }
        break;
    case VERIFY:
        if(got_ok){mac_count=mac_half=mac_quote=0;send_text("AT+CIPSTAMAC?\r\n");enter(MAC);}
        else if((uint16_t)(ticks-since)>120)failure();
        break;
    case MAC:
        if(got_ok && mac_count==6 && !mac_half){send_text("AT+CIPSEND\r\n");enter(STREAM);}
        else if((uint16_t)(ticks-since)>120)failure();
        break;
    case STREAM:
        if(got_ok){
            UosRemoteResetParser();uos_remote.waiting=0;
#if UOS_GUI
            /* Establish the saved transport in the background. No GUI session
             * or emulator starts until an application is explicitly selected. */
            enter(READY);pong_at=retry=ticks;
#else
            UosRemoteRequest(UOS_GUI?UOS_REQ_STREAM_HELLO:UOS_REQ_HELLO,0,uos_memory.banks);enter(HELLO);retry=ticks;
#endif
        }else if((uint16_t)(ticks-since)>120)failure();
        break;
    case READY:
#if UOS_GUI
        if(!uos_remote.waiting && UosShellWantsRemote()){
            UosDesktopTakeSwitch();uos_remote.session=0;
            UosRemoteRequest(UosDesktopHello(),0,uos_memory.banks);enter(HELLO);retry=ticks;break;
        }
#endif
        if(!uos_remote.waiting){
            if((uint16_t)(ticks-retry)>=60){UosUartWrite(0x37);retry=ticks;}
            if((uint16_t)(ticks-pong_at)>600){uos_link_failure_reason=3;failure();}
            break;
        }
        /* Finish an input RPC already in flight when returning to the desktop. */
        if((uint16_t)(ticks-retry)>=30){UosRemoteRetry();retry=ticks;}
        if((uint16_t)(ticks-since)>600){uos_link_failure_reason=3;failure();break;}
        UosRemoteTransmit();break;
    case HELLO:case ONLINE:
#if UOS_GUI
        if(state==ONLINE && !UosShellWantsRemote()){
            enter(READY);pong_at=retry=ticks;break;
        }
        if(state==ONLINE && !uos_remote.waiting && UosDesktopTakeSwitch()){
            uos_remote.session=0;
            UosRemoteRequest(UosDesktopHello(),0,uos_memory.banks);
            enter(HELLO);retry=ticks;
        }
#endif
        if(!uos_remote.waiting && (UOS_GUI || !UosTerminalBusy())){
            UosRemoteRequest(UOS_GUI?(UosDesktopBackend()==3?UOS_REQ_WINDOW_POLL:UOS_REQ_STREAM_POLL):UOS_REQ_POLL,queued_key,uos_memory.banks);queued_key=0;retry=ticks;since=ticks;
        }
        if(uos_remote.waiting){
            if((uint16_t)(ticks-retry)>=30){UosRemoteRetry();retry=ticks;}
            if((uint16_t)(ticks-since)>600){uos_link_failure_reason=3;failure();break;}
        }
        UosRemoteTransmit();break;
    case FAILED:
        if((uint16_t)(ticks-since)>((uint16_t)120u<<attempt)){
            if(attempt<3)++attempt;
            uos_remote.waiting=0;UCSR0B=0;
            PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);enter(RESET);
        }
        break;
    default:break;
    }
}
