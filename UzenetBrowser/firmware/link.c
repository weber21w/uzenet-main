/* GPL-3.0-or-later. Saved Uzenet ESP transport, adapted from UNOS remote/link.c.
 * The browser uses authenticated Room tunnel 11, independent of game services.
 * No persistent UART setting or provisioned connection is rewritten. */
#include <avr/io.h>
#include <uzebox.h>
#include <string.h>
#include <stdio.h>
#include "link.h"
#include "protocol.h"

#ifndef BROWSER_DIRECT
#define BROWSER_DIRECT 0
#endif
#ifndef BROWSER_BAUD
#define BROWSER_BAUD 9600UL
#endif
uint8_t browser_link_state,browser_link_failure,browser_link_error;
static uint8_t position,ok_position,mac_count,mac_half,mac_quote,attempt;
static uint8_t event_head,event_tail,event_kind[32];
static uint16_t event_argument[32],ticks,since,retry;
static uint8_t device[6];
static const uint8_t probe[]={0x20,'U','Z','W','E','B','0','0','1',0x26,0,0,0x35,0};
static void uart_init(uint32_t baud) {
    uint16_t divisor=(uint16_t)((F_CPU+4UL*baud)/(8UL*baud)-1UL);
    UCSR0B=0;UCSR0A=_BV(U2X0);
    UBRR0H=(uint8_t)(divisor>>8);UBRR0L=(uint8_t)divisor;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    InitUartRxBuffer();InitUartTxBuffer();
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
static void enter(uint8_t s) {
    browser_link_state=s;since=ticks;position=ok_position=0;
}
static void fail(uint8_t reason) {
    if(reason!=LINK_FAILURE_SERVER)browser_link_error=0;
    browser_link_failure=reason;enter(LINK_FAILED);
}
static void send_bytes(const uint8_t *p,uint8_t n) {
    /* Every setup command is <64 bytes and the 128-byte TX FIFO is empty at
     * each transition. Never run this helper with an application RPC queued. */
    while(n--)UartSendChar(*p++);
}
static void send_text(const char *s) {send_bytes((const uint8_t *)s,(uint8_t)strlen(s));}
static void transmit(void) {
    BrowserProtocol *s=&browser_protocol;
    while(s->tx_pos<s->request_len) {
        if(UartSendChar(s->request[s->tx_pos])<0)return;
        ++s->tx_pos;
    }
}
void BrowserLinkInit(void) {
    ticks=attempt=event_head=event_tail=browser_link_failure=browser_link_error=0;
#if BROWSER_DIRECT
    /* Development UART endpoint, no ESP/AT handshake. Not a deployed profile. */
    {static const uint8_t direct_device[6]={2,0,0,0,0,1};
     BrowserProtocolInit(direct_device);}
    uart_init(BROWSER_BAUD);enter(LINK_HELLO);
    BrowserProtocolRequest(BROWSER_HELLO,0,0);
#else
    UCSR0B=0;PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);enter(LINK_RESET);
#endif
}
uint8_t BrowserLinkOnline(void) {return browser_link_state==LINK_ONLINE;}
void BrowserLinkGetStatus(BrowserLinkStatus *status) {
    uint16_t elapsed,delay;
    if(!status)return;
    status->stage=browser_link_state;status->failure=browser_link_failure;
    status->error=browser_link_error;status->attempt=attempt;
    status->retry_frames=0;
    if(browser_link_state==LINK_FAILED) {
        elapsed=(uint16_t)(ticks-since);delay=(uint16_t)120u<<attempt;
        if(elapsed<=delay)status->retry_frames=delay-elapsed+1u;
    }
}
uint8_t BrowserLinkEvent(uint8_t kind,uint16_t argument) {
    uint8_t previous=(event_head-1u)&31u;
    if(kind==BROWSER_POINTER && event_head!=event_tail && event_kind[previous]==kind){event_argument[previous]=argument;return 1;}
    uint8_t next=(event_head+1u)&31u;
    if(next==event_tail || kind>BROWSER_CLICK)return 0;
    event_kind[event_head]=kind;event_argument[event_head]=argument;event_head=next;
    return 1;
}
static uint8_t match_ok(uint8_t b) {
    if(b=="OK\r\n"[ok_position]) {
        if(++ok_position==4){ok_position=0;return 1;}
    }else ok_position=(uint8_t)(b=='O');
    return 0;
}
void BrowserLinkPump(void) {
    int16_t v;
    while((v=UartReadChar())>=0) {
        uint8_t b=(uint8_t)v,s=browser_link_state,kind;
        if(s==LINK_HELLO || s==LINK_ONLINE) {
            kind=BrowserProtocolReceive(b);
            if(kind==BROWSER_SESSION){
                enter(LINK_ONLINE);attempt=browser_link_failure=browser_link_error=0;retry=ticks;
            }else if(kind==BROWSER_DENIED){
                browser_link_error=0;fail(LINK_FAILURE_PERMISSION);return;
            }else if(kind==BROWSER_ERROR){
                browser_link_error=browser_protocol.error;fail(LINK_FAILURE_SERVER);return;
            }
            else if(kind)retry=ticks;
        }else if(s==LINK_PING) {
            if(b==0x38){send_bytes(probe,sizeof probe);enter(LINK_PROBE);}
        }else if(s==LINK_PROBE) {
            if(position || b==0x36){if(++position==10)enter(LINK_QUIET);}
        }else if(s==LINK_MAC) {
            if(b=='"') {
                if(!mac_quote){mac_quote=1;mac_count=mac_half=0;}
                else mac_quote=0;
            }else if(mac_quote && b!=':') {
                uint8_t n;
                if(b>='0' && b<='9')n=b-'0';
                else if(b>='a' && b<='f')n=b-'a'+10;
                else if(b>='A' && b<='F')n=b-'A'+10;
                else {mac_quote=0;mac_count=0;continue;}
                if(mac_count<6) {
                    if(!mac_half){device[mac_count]=(uint8_t)(n<<4);mac_half=1;}
                    else {device[mac_count++]|=n;mac_half=0;}
                }
            }
            if(match_ok(b) && mac_count==6 && !mac_half) {
                send_text("AT+CIPSEND\r\n");enter(LINK_STREAM);
            }
        }else if(s==LINK_VERIFY) {
            if(match_ok(b)) {
                mac_count=mac_half=mac_quote=0;
                send_text("AT+CIPSTAMAC?\r\n");enter(LINK_MAC);
            }
        }else if(s==LINK_STREAM && (match_ok(b) || b=='>')) {
            BrowserProtocolInit(device);enter(LINK_HELLO);
            BrowserProtocolRequest(BROWSER_HELLO,0,0);retry=ticks;
        }
    }
    if(browser_link_state==LINK_HELLO || browser_link_state==LINK_ONLINE)transmit();
}
void BrowserLinkFrame(void) {
    uint8_t s=browser_link_state;
    ++ticks;
    switch(s) {
    case LINK_RESET:
        if((uint16_t)(ticks-since)<3)break;
        DDRD&=(uint8_t)~_BV(PD3);PORTD|=_BV(PD3);
        uart_init(9600);enter(LINK_PING);retry=ticks-60u;break;
    case LINK_PING:
        if((uint16_t)(ticks-retry)>=60){UartSendChar(0x37);retry=ticks;}
        if((uint16_t)(ticks-since)>1800)fail(LINK_FAILURE_PING);
        break;
    case LINK_PROBE:if((uint16_t)(ticks-since)>180)fail(LINK_FAILURE_PROBE);break;
    case LINK_QUIET:
        if((uint16_t)(ticks-since)>=90){send_text("+++");enter(LINK_ESCAPE);}break;
    case LINK_ESCAPE:
        if((uint16_t)(ticks-since)>=90) {
#if BROWSER_BAUD == 9600UL
            send_text("AT\r\n");enter(LINK_VERIFY);
#else
            char command[40];
            snprintf(command,sizeof command,"AT+UART_CUR=%lu,8,1,0,0\r\n",(unsigned long)BROWSER_BAUD);
            send_text(command);enter(LINK_BAUD);
#endif
        }break;
    case LINK_BAUD:
        if((uint16_t)(ticks-since)>=12){uart_init(BROWSER_BAUD);send_text("AT\r\n");enter(LINK_VERIFY);}break;
    case LINK_VERIFY:case LINK_MAC:case LINK_STREAM:
        if((uint16_t)(ticks-since)>240)fail(LINK_FAILURE_AT);break;
    case LINK_HELLO:case LINK_ONLINE:
        if(!browser_protocol.waiting && s==LINK_ONLINE) {
            uint8_t event=0;uint16_t arg=0;
            if(event_head!=event_tail) {
                event=event_kind[event_tail];arg=event_argument[event_tail];
                event_tail=(event_tail+1u)&31u;
            }
            BrowserProtocolRequest(BROWSER_POLL,event,arg);since=retry=ticks;
        }
        if(browser_protocol.waiting) {
            if((uint16_t)(ticks-retry)>=60){BrowserProtocolRetry();retry=ticks;}
            if((uint16_t)(ticks-since)>900)fail(LINK_FAILURE_REPLY);
        }
        transmit();break;
    case LINK_FAILED:
        if((uint16_t)(ticks-since)>((uint16_t)120u<<attempt)) {
            uint8_t next=attempt<3?attempt+1u:3u;
            uint8_t failure=browser_link_failure,error=browser_link_error;
            BrowserLinkInit();attempt=next;
            browser_link_failure=failure;browser_link_error=error;
        }break;
    }
}
