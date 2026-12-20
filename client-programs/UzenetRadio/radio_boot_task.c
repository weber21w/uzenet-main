#include "radio_boot_task.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PSTR(s) (s)
#define memcpy_P memcpy
#define memcmp_P memcmp
#define strlen_P strlen
#endif
extern void UzenetPlatformDiagnosticByte(uint8_t) __attribute__((weak));

enum { DONE, TX, LINK, IDENTITY, GUARD_BEFORE, GUARD_AFTER, AT, PROMPT,
       BAUD_SETTLE, NEW_AT, REJECT_PROMPT, RESUME_RETRY, RX_QUIET, SSL_DIAG, FEATURES,
       CHECK };

/* ESP-AT: >20ms idle before +++; >=1s before the next AT command.
 * Three NTSC frames give50ms before escape. Preserve the65-frame post guard. */
/* Commands sent from several states: one flash copy each (PSTR does not merge). */
static const char at_text[]
#ifdef __AVR__
    PROGMEM
#endif
    ="AT\r\n";
static const char unssl_text[] __attribute__((unused))
#ifdef __AVR__
    PROGMEM
#endif
    ="AT+UNSSL?\r\n";
static const char features_text[]
#ifdef __AVR__
    PROGMEM
#endif
    ="AT+F=3FFE\r\n";
static const char cipsend_text[]
#ifdef __AVR__
    PROGMEM
#endif
    ="AT+CIPSEND\r\n";
static const char undiag_text[] __attribute__((unused))
#ifdef __AVR__
    PROGMEM
#endif
    ="AT+UNDIAG?\r\n";
#define ESCAPE_PRE_GUARD_FRAMES 3u
#define ESCAPE_POST_GUARD_FRAMES 65u
/* The resume path follows a 25-second link wait and a diagnosis that has
 * already found Wi-Fi and a saved link; slow TLS reconnects get 30 more. */
#define RESUME_FRAMES 1800u

/* Shared initializer keeps the added policy handshake within application flash.
 * This foreground helper never changes interrupt or scanline timing. */
static __attribute__((noinline)) void wait_state(radio_boot_task_t *t, uint8_t state, uint16_t now, uint16_t limit)
{
    UzenetPlatformLinkPin(0u); /* a start pulse ends with the link state */
    t->state=state; t->since=now; t->limit=limit;
    t->ok=7u;t->error=t->fail=0u;
    t->rejected=t->rx_count=0u;
    t->rx_tail_pos=t->rx_tail_count=0u;
}
/* Deferred-link firmware holds the saved link until PA7 (ESP GPIO0) is low
 * 150..400 ms: 12 frames, from 0.5 s into each 1.5 s while no pong has come.
 * Not sooner: the link stage can start as an ESP reset ends, and GPIO0 low
 * then selects the ROM bootloader. A running link and older firmware ignore
 * the pulse. Kept out of line so RadioBootPoll needs no stack frame, whose
 * stack-pointer update would briefly mask interrupts. */
static __attribute__((noinline)) void link_pulse(const radio_boot_task_t *t, uint16_t now)
{
    uint16_t age=(uint16_t)(now-t->since);
    uint8_t phase=(uint8_t)(age%90u);
    UzenetPlatformLinkPin(phase>=30u && phase<42u && age<t->limit);
}
static void finish(radio_boot_task_t *t, uint8_t result)
{
    t->failed_state=t->state;
    if(t->state==REJECT_PROMPT){
        t->rejected=1u;
        t->rx_count=t->received;
    }
    t->result=result; t->state=DONE;
    UzenetPlatformLinkPin(0u);
}
uint8_t RadioBootFailureStage(const radio_boot_task_t *t)
{
    switch(t->failed_state){
    case AT:return RADIO_BOOT_STAGE_ESCAPE;
    case BAUD_SETTLE:case REJECT_PROMPT:return RADIO_BOOT_STAGE_UART;
    case NEW_AT:return RADIO_BOOT_STAGE_VERIFY;
    case FEATURES:return RADIO_BOOT_STAGE_FEATURES;
    case RX_QUIET:return RADIO_BOOT_STAGE_DRAIN;
    case PROMPT:case RESUME_RETRY:return RADIO_BOOT_STAGE_SEND;
    case LINK:return RADIO_BOOT_STAGE_LINK;
    case IDENTITY:return RADIO_BOOT_STAGE_ID;
    default:return RADIO_BOOT_STAGE_TX;
    }
}
static void send_text(radio_boot_task_t *t, const char *text, uint8_t next,
                       uint16_t now, uint16_t limit)
{
    /* AT text lives in flash: the Radio has little SRAM to spare. */
    t->length=(uint8_t)strlen_P(text);
    memcpy_P(t->bytes,text,t->length);
    t->position=0u; t->next=next;
    wait_state(t,TX,now,limit);
}
static void start_link(radio_boot_task_t *t,uint16_t now,uint16_t limit)
{
    wait_state(t,LINK,now,limit);
    t->ping=now-60u;
}
static void record_rx(radio_boot_task_t *t,uint8_t b)
{
    if(t->rx_count<255u)++t->rx_count;
    t->rx_tail[t->rx_tail_pos]=b;t->rx_tail_pos=(t->rx_tail_pos+1u)&15u;
    if(t->rx_tail_count<16u)++t->rx_tail_count;
}
/* AT terminal replies must occupy a whole line. An unsolicited diagnostic
 * containing ERROR/FAIL is not itself the response to our AT command. */
static uint8_t response_line(radio_boot_task_t *t,uint8_t b)
{
    if(b=='\r'){t->fail=1u;return 0u;}
    if(b=='\n'){
        uint8_t result=(t->ok&1u) && t->error==2u?1u:
            (((t->ok&2u) && t->error==5u) || ((t->ok&4u) && t->error==4u))?2u:0u;
        t->ok=7u;t->error=t->fail=0u;return result;
    }
    uint8_t p=t->error;
    if(t->fail)t->ok=0u;
    if(p>=2u || b!=(uint8_t)"OK"[p])t->ok&=(uint8_t)~1u;
    if(p>=5u || b!=(uint8_t)"ERROR"[p])t->ok&=(uint8_t)~2u;
    if(p>=4u || b!=(uint8_t)"FAIL"[p])t->ok&=(uint8_t)~4u;
    if(t->error<255u)++t->error;
    return 0u;
}
static void start_quiet(radio_boot_task_t *t,uint16_t now)
{
    wait_state(t,RX_QUIET,now,120u);t->ping=now;
}
void RadioBootBegin(radio_boot_task_t *t,uint8_t operation,uint16_t now,
                    uint16_t frames,uint32_t baud,const uint8_t *rom)
{
    memset(t,0,sizeof(*t)); t->operation=operation; t->baud=baud; t->started=now;
    t->result=UZENET_BOOT_OK;
    if(operation==RADIO_BOOT_LINK){start_link(t,now,frames);return;}
    if(operation==RADIO_BOOT_IDENTIFY){
        t->bytes[0]=UZENET_CMD_ROM_IDENTIFY;
        memcpy(t->bytes+1u,rom,8u);
        t->bytes[9]=UZENET_CMD_SET_AUTO_FILTER;
        t->bytes[10]=t->bytes[11]=0u;
        t->bytes[12]=UZENET_CMD_CHECK_RSVP;t->bytes[13]=0u;
        t->length=14u;t->next=IDENTITY;
        wait_state(t,TX,now,frames);return;
    }
    wait_state(t,GUARD_BEFORE,now,ESCAPE_PRE_GUARD_FRAMES);
}
uint8_t RadioBootPoll(radio_boot_task_t *t,uint16_t now)
{
    uint8_t expired=(uint16_t)(now-t->since)>=t->limit;
    if(t->state==DONE)return 1u;
    if(t->state==RX_QUIET){
        for(uint8_t n=0u;n<16u;++n){
            int16_t b=UzenetPlatformUartGet();if(b<0)break;
            record_rx(t,(uint8_t)b);t->ping=now;
        }
        if((uint16_t)(now-t->ping)>=6u){
            /* Only bytes arriving after the clean AT line is sent can enter
             * its freshly reset response parser. No blocking drain loops. */
            send_text(t,at_text,NEW_AT,now,120u);
        }else if(expired)finish(t,UZENET_BOOT_BAUD_FAILED);
        return t->state==DONE;
    }
#if (defined(RADIO_SSL_FAULT_DIAGNOSTICS) && RADIO_SSL_FAULT_DIAGNOSTICS) || (defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS) || (defined(RADIO_FIRMWARE_DEBUG) && RADIO_FIRMWARE_DEBUG)
    if(t->state==SSL_DIAG){
        for(uint8_t n=0u;n<16u;++n){
            int16_t b=UzenetPlatformUartGet();if(b<0)break;
            record_rx(t,(uint8_t)b);
            if(UzenetPlatformDiagnosticByte)UzenetPlatformDiagnosticByte((uint8_t)b);
            if(response_line(t,(uint8_t)b)){expired=1u;break;}
        }
        if(expired){
#if defined(RADIO_FIRMWARE_DEBUG) && RADIO_FIRMWARE_DEBUG && !(defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS)
            if(t->operation==RADIO_BOOT_BAUD){send_text(t,at_text,AT,now,120u);return 0u;}
#endif
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
            if(t->operation==RADIO_BOOT_BAUD){
                /* Read-only stream-failure evidence, before the recovery
                 * reset discards Wi-Fi/TLS diagnostics. Command mode was
                 * established by a complete AT/OK reply. */
                if(t->verify_retry==1u){
                    t->verify_retry=2u;
                    send_text(t,undiag_text,SSL_DIAG,now,600u);return 0u;
                }
                if(t->verify_retry==2u){
                    t->verify_retry=3u;
                    send_text(t,PSTR("AT+CWRECONNCFG?\r\n"),SSL_DIAG,now,600u);return 0u;
                }
                if(t->verify_retry==3u){
                    t->verify_retry=4u;
                    send_text(t,PSTR("AT+CWAUTOCONN?\r\n"),SSL_DIAG,now,600u);return 0u;
                }
                send_text(t,at_text,AT,now,120u);return 0u;
            }
#endif
#if defined(RADIO_SSL_ENDPOINT_QUERY) && RADIO_SSL_ENDPOINT_QUERY
            /* Test-only public configuration/status. Never reads a key,
             * password, certificate payload, or private SDK storage. */
            const char *query=NULL;
            switch(t->verify_retry){
            case 1u:query=PSTR("AT+CIPSSLCCONF?\r\n");break;
            case 2u:query=PSTR("AT+CIPSSLCCN?\r\n");break;
            case 3u:query=PSTR("AT+CIPSSLCSNI?\r\n");break;
            case 4u:query=PSTR("AT+CIPSNTPCFG?\r\n");break;
            case 5u:query=PSTR("AT+CIPSNTPTIME?\r\n");break;
            case 6u:query=PSTR("AT+CIPRECONNINTV?\r\n");break;
            case 7u:query=PSTR("AT+SAVETRANSLINK?\r\n");break;
            case 8u:query=PSTR("AT+CIPSTATUS\r\n");break;
#if defined(RADIO_SSL_ENDPOINT_PROBE) && RADIO_SSL_ENDPOINT_PROBE
            /* Explicit temporary diagnostic connection. Does not change the
             * saved profile, authentication mode, CA or client certificate. */
            case 9u:query=PSTR("AT+CIPSTART=\"SSL\",\"uzenet.us\",34567\r\n");break;
            case 10u:query=unssl_text;break;
#endif
            }
            if(query){++t->verify_retry;send_text(t,query,SSL_DIAG,now,1800u);return 0u;}
#endif
            wait_state(t,RESUME_RETRY,now,60u);
        }
        return 0u;
    }
#endif
    if(t->state==RESUME_RETRY){
        if((uint16_t)(now-t->started)>=RESUME_FRAMES){
            finish(t,UZENET_BOOT_LINK_FAILED);return 1u;
        }
        if(expired){
            UzenetPlatformUartFlushRx();
            send_text(t,cipsend_text,PROMPT,now,120u);
        }
        return 0u;
    }
    if(t->state==TX){
        if(UzenetPlatformUartTryPut(t->bytes[t->position])){
            if(++t->position==t->length)wait_state(t,t->next,now,t->limit);
        }else if(expired)finish(t,UZENET_BOOT_SEND_FAILED);
        return t->state==DONE;
    }
    if(t->state==GUARD_BEFORE){
        for(uint8_t n=0u;n<16u;++n)if(UzenetPlatformUartGet()<0)break;
        if(expired)send_text(t,PSTR("+++"),GUARD_AFTER,now,ESCAPE_POST_GUARD_FRAMES);
        return 0u;
    }
    if(t->state==GUARD_AFTER){
        for(uint8_t n=0u;n<16u;++n)if(UzenetPlatformUartGet()<0)break;
        if(expired){UzenetPlatformUartFlushRx();send_text(t,at_text,AT,now,900u);}
        return 0u;
    }
    if(t->state==LINK)link_pulse(t,now);
    if(t->state==LINK && (uint16_t)(now-t->ping)>=60u){
        if(UzenetPlatformUartTryPut(UZENET_CMD_LINK_PING))t->ping=now;
    }
    for(uint8_t count=0u;count<16u;++count){
        int16_t r=UzenetPlatformUartGet();if(r<0)break;
        uint8_t b=(uint8_t)r;
        record_rx(t,b);
        if(t->state==LINK){
            if(b==UZENET_EVT_LINK_PONG){finish(t,UZENET_BOOT_OK);return 1u;}
        }else if(t->state==IDENTITY){
            if(!t->received && b!=UZENET_EVT_RSVP_RESULT)continue;
            t->bytes[t->received++]=b;
            if(t->received==10u){finish(t,UZENET_BOOT_OK);return 1u;}
        }else if(t->state==PROMPT || t->state==REJECT_PROMPT){
            if(b=='>'){
                if(t->state==REJECT_PROMPT)finish(t,UZENET_BOOT_BAUD_FAILED);
                else start_link(t,now,t->operation==RADIO_BOOT_BAUD?300u:1800u);
                return t->state==DONE;
            }
            if(response_line(t,b)==2u){
                /* An explicit rejection leaves command mode intact. Saved
                 * TLS may still be reconnecting, so retry once per second.
                 * A missing prompt is ambiguous and must never cause another
                 * AT command to be injected into a possible raw tunnel. */
                if((t->operation==RADIO_BOOT_RESUME || t->operation==RADIO_BOOT_BAUD) &&
                   (uint16_t)(now-t->started)<RESUME_FRAMES){
#if defined(RADIO_SSL_FAULT_DIAGNOSTICS) && RADIO_SSL_FAULT_DIAGNOSTICS
                    if(t->operation==RADIO_BOOT_RESUME && !t->verify_retry){
                        ++t->verify_retry;
                        /* Read-only custom-firmware TLS status, only after
                         * an explicit rejection established command mode. */
                        send_text(t,unssl_text,SSL_DIAG,now,600u);return 0u;
                    }
#endif
                    wait_state(t,RESUME_RETRY,now,60u);return 0u;
                }
                t->rejected=1u;finish(t,UZENET_BOOT_LINK_FAILED);return 1u;
            }
        }else if(t->state==CHECK){
            /* Each query needs the first character after a ':'. The echoes
             * have none, and "STATUS:<n>" precedes any "+CIPSTATUS:" line.
             * The field being asked is '?' until it is answered. */
            if(t->received==':'){
                if(!t->link_mode){if(t->link_status=='?')t->link_status=b;}
                else if(t->link_mode=='?')t->link_mode=b;
            }
            t->received=b;
            if(response_line(t,b)){
                if(!t->link_mode){
                    t->link_mode='?';
                    send_text(t,PSTR("AT+CIPMODE?\r\n"),CHECK,now,180u);return 0u;
                }
                /* ESP-AT STATUS 0/1/5: no IP. A saved link (SAVETRANSLINK)
                 * boots in passthrough, so CIPMODE stays 1 after the escape;
                 * 0 means no saved link. Anything unclear: resume as before. */
                uint8_t s=t->link_status;
                if(s=='0' || s=='1' || s=='5'){finish(t,UZENET_BOOT_NO_WIFI);return 1u;}
                if(t->link_mode=='0'){finish(t,UZENET_BOOT_NOT_SET_UP);return 1u;}
                send_text(t,features_text,FEATURES,now,600u);return 0u;
            }
        }else if(t->state==BAUD_SETTLE){
            if(response_line(t,b)==2u){
                t->received=t->rx_count;
                send_text(t,cipsend_text,REJECT_PROMPT,now,120u);return 0u;
            }
        }else{
            uint8_t response=response_line(t,b);
            uint8_t ok=response==1u,bad=response==2u;
            if(ok){
                if(t->state==AT && t->operation==RADIO_BOOT_RESUME && !t->link_status){
                    /* Command mode is proven. Before resuming, learn why the
                     * link did not answer: no Wi-Fi IP, or no saved link. */
                    t->link_status='?';
                    send_text(t,PSTR("AT+CIPSTATUS\r\n"),CHECK,now,180u);return 0u;
                }
                if(t->state==AT){
                    /* Universal firmware flags; only this client chooses the
                     * policy. Every ESP reset/reconnect reapplies it. */
                    send_text(t,features_text,FEATURES,now,600u);return 0u;
                }
                if(t->state==FEATURES && t->operation==RADIO_BOOT_BAUD){
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
                    if(!t->verify_retry){
                        t->verify_retry=1u;
                        send_text(t,unssl_text,SSL_DIAG,now,600u);return 0u;
                    }
                    t->verify_retry=0u;
#elif defined(RADIO_FIRMWARE_DEBUG) && RADIO_FIRMWARE_DEBUG
                    if(!t->verify_retry){t->verify_retry=1u;send_text(t,undiag_text,SSL_DIAG,now,600u);return 0u;}
                    t->verify_retry=0u;
#endif
                    /* snprintf pulls in a large AVR formatter; build the small
                     * decimal command in the task's existing TX storage. */
                    char digits[7];uint8_t n=0u;uint32_t baud=t->baud;
                    do{digits[n++]='0'+baud%10u;baud/=10u;}while(baud);
                    memcpy_P(t->bytes,PSTR("AT+UART_CUR="),12u);uint8_t p=12u;
                    while(n)t->bytes[p++]=digits[--n];
                    memcpy_P(t->bytes+p,PSTR(",8,1,0,0\r\n"),10u);t->length=p+10u;
                    t->position=0u;t->next=BAUD_SETTLE;wait_state(t,TX,now,12u);
                }else send_text(t,cipsend_text,PROMPT,now,120u);
                return 0u;
            }
            if(bad){t->rejected=1u;expired=1u;break;}
        }
    }
    if(t->state==BAUD_SETTLE && expired){
        UzenetPlatformUartReopen(t->baud);UzenetPlatformUartFlushRx();
        start_quiet(t,now);return 0u;
    }
    if(expired){
        if(t->state==PROMPT){
            /* A lost '>' cannot justify injecting another AT line into a
             * possible raw SSL tunnel. Probe for actual peer data instead. */
            start_link(t,now,t->operation==RADIO_BOOT_BAUD?300u:1800u);
        }else if(t->state==NEW_AT && t->verify_retry<2u){
            /* The speed has changed; stay at this speed. A transitional or
             * partial AT line must not make us switch baud again immediately.
             * Wait for 100 ms without RX, then try a fresh complete AT line. */
            ++t->verify_retry;start_quiet(t,now);
        }else if(t->state==CHECK){
            send_text(t,features_text,FEATURES,now,600u); /* no answer: resume as before */
        }else if(t->state==AT && t->rejected && !t->retry++){
            UzenetPlatformUartFlushRx();send_text(t,at_text,AT,now,900u);
        }else finish(t,t->state==LINK?UZENET_BOOT_NO_LINK:
                        t->state==IDENTITY || t->state==FEATURES?UZENET_BOOT_BAD_REPLY:UZENET_BOOT_BAUD_FAILED);
    }
    return t->state==DONE;
}
