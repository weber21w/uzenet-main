#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "radio_boot_task.h"

static unsigned rxlen,rxpos,txlen,linepos,rawpos,plus,waits,reopens;
static uint8_t rx[4096],tx[4096];
static uint16_t tx_frame[4096];
static char line[96];
static uint8_t command_mode,ready,drop,reject,fail_send,drop_verify,reject_escape;
static unsigned send_attempts,send_reject_count,verify_attempts,verify_reject_count;
static uint32_t baud;
static uint16_t frame_now,reopen_frame,run_start,link_delay;
static uint8_t drop_prompt,at_pending,at_silent,prompt_urc,prompt_fail;
static uint16_t at_delay,at_due;
static uint8_t delayed_junk,noise,late_sent,verify_urc,uart_urc;
static unsigned ssl_queries,diag_queries,diag_bytes;
void UzenetPlatformDiagnosticByte(uint8_t b){(void)b;++diag_bytes;}
static uint8_t ssl_query_error,feature_reject;
/* Resume diagnosis: STATUS / CIPMODE digits ('\0' = ERROR), echo, silence. */
static char wifi_status,cip_mode;static uint8_t echo,status_silent;
static unsigned status_queries,mode_queries;
static void feed(const char *s){while(*s){assert(rxlen<sizeof(rx));rx[rxlen++]=(uint8_t)*s++;}}
static void reset(void){rxlen=rxpos=txlen=linepos=rawpos=plus=waits=reopens=0u;
    command_mode=drop=reject=fail_send=drop_verify=reject_escape=0u;ready=1u;baud=9600u;
    send_attempts=send_reject_count=verify_attempts=verify_reject_count=0u;
    ssl_queries=diag_queries=diag_bytes=ssl_query_error=feature_reject=0u;
    wifi_status=cip_mode=0;echo=status_silent=0u;status_queries=mode_queries=0u;
    delayed_junk=noise=late_sent=verify_urc=uart_urc=prompt_urc=prompt_fail=0u;frame_now=reopen_frame=link_delay=drop_prompt=at_pending=at_silent=at_delay=at_due=0u;}
/* PA7 start pulse: edges seen by the fake pin, as offsets from run_start. */
static uint8_t pin_low;static unsigned pin_pulses,pin_first_low,pin_last_length,pin_low_at;
void UzenetPlatformLinkPin(uint8_t low){
    if(low && !pin_low){pin_low_at=(uint16_t)(frame_now-run_start);if(!pin_pulses)pin_first_low=pin_low_at;}
    if(!low && pin_low){++pin_pulses;pin_last_length=(uint16_t)(frame_now-run_start)-pin_low_at;}
    pin_low=low;
}
static void pin_reset(void){pin_low=0u;pin_pulses=pin_first_low=pin_last_length=pin_low_at=0u;}
int16_t UzenetPlatformUartGet(void){return rxpos<rxlen?rx[rxpos++]:-1;}
void UzenetPlatformUartFlushRx(void){rxpos=rxlen;}
void UzenetPlatformUartReopen(uint32_t b){baud=b;++reopens;reopen_frame=frame_now;}
void UzenetPlatformWaitFrame(void){++waits;assert(!"state machine called a blocking wait");}
uint8_t UzenetPlatformUartTryPut(uint8_t b)
{
    if(!ready)return 0u;
    assert(txlen<sizeof(tx));tx_frame[txlen]=frame_now;tx[txlen++]=b;
    if(!command_mode){
        if(b=='+'){if(++plus==3u){command_mode=1u;linepos=0u;plus=0u;}return 1u;}
        plus=0u;
        if(b==0x37u && !rawpos){if(!drop && (uint16_t)(frame_now-run_start)>=link_delay)feed("8");return 1u;}
        if(++rawpos==14u){feed("\x36\x01\x02\x03\x04\x05\x06\x07\x08\x09");rawpos=0u;}
        return 1u;
    }
    assert(linepos<sizeof(line)-1u);line[linepos++]=(char)b;
    if(linepos>=2u && line[linepos-2u]=='\r' && b=='\n'){
        line[linepos]=0;
        if(echo)feed(line);
        if(!strcmp(line,"AT+CIPSTATUS\r\n")){
            ++status_queries;
            if(status_silent){}
            else if(!wifi_status)feed("ERROR\r\n");
            else{
                char reply[96];
                snprintf(reply,sizeof(reply),"STATUS:%c\r\n%sOK\r\n",wifi_status,
                    wifi_status=='3'?"+CIPSTATUS:0,\"SSL\",\"203.0.113.7\",34567,50000,0\r\n":"");
                feed(reply);
            }
        }
        else if(!strcmp(line,"AT+CIPMODE?\r\n")){
            ++mode_queries;
            if(!cip_mode)feed("ERROR\r\n");
            else feed(cip_mode=='1'?"+CIPMODE:1\r\nOK\r\n":"+CIPMODE:0\r\nOK\r\n");
        }
        else if(!strcmp(line,"AT\r\n")){
            if(reopens){
                ++verify_attempts;
                if(delayed_junk)assert((uint16_t)(frame_now-reopen_frame)>=9u);
            }
            if(!reopens && reject_escape)feed("ERROR\r\n");
            else if(reopens && verify_attempts<=verify_reject_count)feed("AT\r\r\n\r\nERROR\r\n");
            else if(reopens && verify_urc)feed("SSL ERROR\r\nSEND FAIL\r\nOK\r\n");
            else if(reopens && drop_verify){if(drop_verify==2u)feed("AT\r\n");}
            else if(at_silent && !reopens){ }
            else if(at_delay && !reopens){at_pending=1u;at_due=frame_now+at_delay;feed("busy p...\r\n");}
            else feed("OK\r\n");
        }
        else if(!strcmp(line,"AT+F=3FFE\r\n")){if(feature_reject!=2u)feed(feature_reject?"ERROR\r\n":"OK\r\n");}
        else if(!strcmp(line,"AT+UNSSL?\r\n")){
            ++ssl_queries;
            feed(ssl_query_error?"ERROR\r\n":"+UNSSL:1,2,3,4,5,6,0,4,1\r\n+UNWIFI:1000,3,200\r\nOK\r\n");
        }
        else if(!strcmp(line,"AT+UNDIAG?\r\n")){
            ++diag_queries;
            feed(ssl_query_error?"ERROR\r\n":"+UNDIAG:0,000000000000000000000000000000000000000000000000\r\nOK\r\n");
        }
        else if(!strcmp(line,"AT+CWRECONNCFG?\r\n")){
            feed(ssl_query_error?"ERROR\r\n":"+CWRECONNCFG:1,0\r\nOK\r\n");
        }
        else if(!strcmp(line,"AT+CWAUTOCONN?\r\n")){
            feed(ssl_query_error?"ERROR\r\n":"+CWAUTOCONN:1\r\nOK\r\n");
        }
        else if(!strncmp(line,"AT+UART_CUR=",12u)){
            if(uart_urc)feed("SSL ERROR\r\nSEND FAIL\r\n");
            feed(reject?"ERROR\r\n":"OK\r\n");
        }
        else if(!strcmp(line,"AT+CIPSEND\r\n")){
            ++send_attempts;
            if(prompt_urc)feed("SSL ERROR\r\nSEND FAIL\r\nNOTERROR\r\n");
            if(prompt_fail && send_attempts==1u)feed("FAIL\r\n");
            else if(fail_send || send_attempts<=send_reject_count)feed("ERROR\r\n");
            else{feed(drop_prompt?"OK\r\n":"OK\r\n>");command_mode=0u;rawpos=0u;}
        }else feed("ERROR\r\n");
        linepos=0u;
    }
    return 1u;
}
static void run(radio_boot_task_t *t,uint16_t start,unsigned maximum)
{
    run_start=start;
    for(unsigned frame=0;frame<maximum;++frame){
        frame_now=(uint16_t)(start+frame);
        if(at_pending && (int16_t)(frame_now-at_due)>=0){feed("OK\r\n");at_pending=0u;}
        if(reopens && delayed_junk && !late_sent && (uint16_t)(frame_now-reopen_frame)>=3u){
            feed("ERROR\r\n");late_sent=1u;
        }
        if(reopens && noise)feed("?");
        /* Many foreground polls per frame; TX must still yield between bytes. */
        for(unsigned poll=0;poll<40u;++poll){
            unsigned before=txlen;
            uint8_t done=RadioBootPoll(t,(uint16_t)(start+frame));
            assert(txlen<=before+1u);assert(waits==0u);
            if(done)return;
        }
    }
    assert(!"operation failed to finish before bounded deadline");
}
int main(void)
{
    radio_boot_task_t t;
    static const uint8_t rom[8]={'T','E','S','T','0','0','0','1'};
    reset();command_mode=1u;feature_reject=1u;
    RadioBootBegin(&t,RADIO_BOOT_RESUME,0u,0u,0u,0);run(&t,0u,900u);
    assert(t.result==UZENET_BOOT_BAD_REPLY && RadioBootFailureStage(&t)==RADIO_BOOT_STAGE_FEATURES);
    assert(send_attempts==0u);
    reset();command_mode=1u;feature_reject=2u;
    RadioBootBegin(&t,RADIO_BOOT_RESUME,65500u,0u,0u,0);run(&t,65500u,900u);
    assert(t.result==UZENET_BOOT_BAD_REPLY && RadioBootFailureStage(&t)==RADIO_BOOT_STAGE_FEATURES);
    assert(send_attempts==0u);

    reset();pin_reset();RadioBootBegin(&t,RADIO_BOOT_LINK,65530u,120u,0u,0);run(&t,65530u,121u);
    assert(t.result==UZENET_BOOT_OK && txlen==1u && !pin_pulses && !pin_low);
    reset();pin_reset();drop=1u;RadioBootBegin(&t,RADIO_BOOT_LINK,65500u,120u,0u,0);run(&t,65500u,121u);
    assert(t.result==UZENET_BOOT_NO_LINK);
    /* No pong: 12-frame start pulses 0.5 s into each 1.5 s, never at the
     * start (an ESP reset may just have ended), released when the stage ends. */
    assert(pin_pulses==1u && pin_first_low==30u && pin_last_length==12u && !pin_low);
    reset();pin_reset();link_delay=50u;RadioBootBegin(&t,RADIO_BOOT_LINK,0u,300u,0u,0);run(&t,0u,301u);
    assert(t.result==UZENET_BOOT_OK && pin_pulses==1u && !pin_low);
    puts("PASS: the link stage sends 200 ms PA7 start pulses from 0.5 s while no pong comes and releases the pin when it ends");
    reset();RadioBootBegin(&t,RADIO_BOOT_IDENTIFY,0u,300u,0u,rom);run(&t,0u,301u);
    assert(t.result==UZENET_BOOT_OK && t.received==10u && t.bytes[0]==0x36u && t.bytes[9]==9u);
    reset();command_mode=1u;feed("garbage\r\n");
    RadioBootBegin(&t,RADIO_BOOT_RESUME,65500u,0u,0u,0);run(&t,65500u,700u);
    assert(t.result==UZENET_BOOT_OK && !command_mode && !reopens);
    reset();command_mode=1u;prompt_urc=1u;
    RadioBootBegin(&t,RADIO_BOOT_RESUME,0u,0u,0u,0);run(&t,0u,700u);
    assert(t.result==UZENET_BOOT_OK && send_attempts==1u && !command_mode);
    reset();command_mode=1u;prompt_fail=1u;
    RadioBootBegin(&t,RADIO_BOOT_RESUME,0u,0u,0u,0);run(&t,0u,700u);
    assert(t.result==UZENET_BOOT_OK && send_attempts==2u && !command_mode);
    reset();RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,223460u,0);run(&t,0u,700u);
    assert(t.result==UZENET_BOOT_OK && baud==223460u && reopens==1u && !command_mode);
    assert(strstr((char*)tx,"AT+UART_CUR=223460,8,1,0,0\r\n"));
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
    assert(ssl_queries==1 && diag_queries==1);
#elif defined(RADIO_FIRMWARE_DEBUG) && RADIO_FIRMWARE_DEBUG
    assert(!ssl_queries && diag_queries==1 && diag_bytes>0);
#else
    assert(!ssl_queries && !diag_queries);
#endif
    /* The short pre-escape wait still exceeds20ms, while post-escape
     * silence exceeds1s. Repeat over a wrapping frame counter. */
    assert(tx[0]=='+' && tx[1]=='+' && tx[2]=='+');
    assert(tx_frame[0]>=3u && tx_frame[0]<=4u);
    assert((uint16_t)(tx_frame[3]-tx_frame[2])>=65u);
    reset();RadioBootBegin(&t,RADIO_BOOT_BAUD,65534u,0u,115200u,0);run(&t,65534u,700u);
    assert(t.result==UZENET_BOOT_OK);
    assert((uint16_t)(tx_frame[0]-65534u)>=3u && (uint16_t)(tx_frame[0]-65534u)<=4u);
    assert((uint16_t)(tx_frame[3]-tx_frame[2])>=65u);
    reset();send_reject_count=2u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,223460u,0);run(&t,0u,1801u);
    assert(t.result==UZENET_BOOT_OK && send_attempts==3u && reopens==1u && !command_mode);
    reset();delayed_junk=1u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,65500u,0u,115200u,0);run(&t,65500u,900u);
    assert(t.result==UZENET_BOOT_OK && late_sent && verify_attempts==1u && reopens==1u);
    reset();verify_urc=1u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,115200u,0);run(&t,0u,900u);
    assert(t.result==UZENET_BOOT_OK && verify_attempts==1u && reopens==1u);
    reset();uart_urc=1u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,115200u,0);run(&t,0u,900u);
    assert(t.result==UZENET_BOOT_OK && verify_attempts==1u && reopens==1u);
    reset();noise=1u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,115200u,0);run(&t,0u,900u);
    assert(t.result==UZENET_BOOT_BAUD_FAILED && RadioBootFailureStage(&t)==RADIO_BOOT_STAGE_DRAIN);
    assert(!verify_attempts && !t.rejected && t.rx_count>100u);
    reset();verify_reject_count=1u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,115200u,0);run(&t,0u,900u);
    assert(t.result==UZENET_BOOT_OK && verify_attempts==2u && reopens==1u && baud==115200u);
    reset();verify_reject_count=10u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,115200u,0);run(&t,0u,900u);
    assert(t.result==UZENET_BOOT_BAUD_FAILED && verify_attempts==3u && reopens==1u);
    assert(t.rejected && t.rx_count==14u && t.rx_tail_count==14u);
    assert(!memcmp(t.rx_tail,"AT\r\r\n\r\nERROR\r\n",14u));
    assert(RadioBootFailureStage(&t)==RADIO_BOOT_STAGE_VERIFY);
    reset();drop_verify=1u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,223460u,0);run(&t,0u,900u);
    assert(t.result==UZENET_BOOT_BAUD_FAILED && RadioBootFailureStage(&t)==RADIO_BOOT_STAGE_VERIFY);
    assert(!t.rejected && t.rx_count==0u && reopens==1u);
    reset();drop_verify=2u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,223460u,0);run(&t,0u,900u);
    assert(RadioBootFailureStage(&t)==RADIO_BOOT_STAGE_VERIFY && t.rx_count==4u);
    reset();reject_escape=1u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,223460u,0);run(&t,0u,900u);
    assert(t.result==UZENET_BOOT_BAUD_FAILED && RadioBootFailureStage(&t)==RADIO_BOOT_STAGE_ESCAPE);
    assert(t.rejected && !reopens);
    reset();drop=1u;
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,223460u,0);run(&t,0u,900u);
    assert(t.result==UZENET_BOOT_NO_LINK && RadioBootFailureStage(&t)==RADIO_BOOT_STAGE_LINK);
    reset();reject=1u;RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,223460u,0);run(&t,0u,700u);
    assert(t.result==UZENET_BOOT_BAUD_FAILED && !reopens && baud==9600u && !command_mode);
    assert(RadioBootFailureStage(&t)==RADIO_BOOT_STAGE_UART && t.rejected);
    reset();send_reject_count=12u;
    RadioBootBegin(&t,RADIO_BOOT_RESUME,65500u,0u,0u,0);run(&t,65500u,1801u);
    assert(t.result==UZENET_BOOT_OK && send_attempts==13u && !command_mode && !reopens);
    reset();fail_send=1u;RadioBootBegin(&t,RADIO_BOOT_RESUME,0u,0u,0u,0);run(&t,0u,5401u);
    assert(t.result==UZENET_BOOT_LINK_FAILED);
    assert(send_attempts>10u && send_attempts<91u && command_mode);
    reset();ready=0u;RadioBootBegin(&t,RADIO_BOOT_IDENTIFY,0u,10u,0u,rom);run(&t,0u,11u);
    assert(t.result==UZENET_BOOT_SEND_FAILED && !txlen);
    reset();RadioBootBegin(&t,RADIO_BOOT_IDENTIFY,0u,10u,0u,rom);
    for(unsigned i=0;i<14u;++i)RadioBootPoll(&t,0u);
    rxlen=rxpos=0u;run(&t,0u,11u);assert(t.result==UZENET_BOOT_BAD_REPLY);
    /* Slow TLS, a missing prompt, deadline edges and wrapping frame ticks. */
    reset();send_reject_count=25u;
    RadioBootBegin(&t,RADIO_BOOT_RESUME,65500u,0u,0u,0);run(&t,65500u,5401u);
    assert(t.result==UZENET_BOOT_OK && send_attempts==26u);
    reset();drop_prompt=1u;
    RadioBootBegin(&t,RADIO_BOOT_RESUME,65500u,0u,0u,0);run(&t,65500u,2200u);
    assert(t.result==UZENET_BOOT_OK && send_attempts==1u);
    for(unsigned delay=60u;delay<=120u;delay+=60u){
        reset();link_delay=delay;
        RadioBootBegin(&t,RADIO_BOOT_LINK,65500u,120u,0u,0);run(&t,65500u,121u);
        assert(t.result==UZENET_BOOT_OK);
    }
    reset();link_delay=900u;
    RadioBootBegin(&t,RADIO_BOOT_LINK,65500u,1800u,0u,0);run(&t,65500u,1801u);
    assert(t.result==UZENET_BOOT_OK);
    for(uint16_t delay=300u;delay<=899u;delay+=599u){
        reset();at_delay=delay;
        RadioBootBegin(&t,RADIO_BOOT_RESUME,65500u,0u,0u,0);run(&t,65500u,2000u);
        assert(t.result==UZENET_BOOT_OK && send_attempts==1u && !t.retry);
    }
    reset();link_delay=3600u;
    RadioBootBegin(&t,RADIO_BOOT_LINK,65500u,5400u,0u,0);run(&t,65500u,5401u);
    assert(t.result==UZENET_BOOT_OK);
    reset();at_silent=1u;
    RadioBootBegin(&t,RADIO_BOOT_RESUME,65500u,0u,0u,0);run(&t,65500u,1400u);
    assert(t.result==UZENET_BOOT_BAUD_FAILED && !t.retry && send_attempts==0u);
    assert(txlen==7u && !memcmp(tx,"+++AT\r\n",7u));
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
    for(unsigned reject_diag=0;reject_diag<2;reject_diag++){
        reset();baud=115200u;ssl_query_error=reject_diag;
        RadioBootBegin(&t,RADIO_BOOT_BAUD,65500u,0u,9600u,0);run(&t,65500u,2000u);
        assert(t.result==UZENET_BOOT_OK && ssl_queries==1 && diag_queries==1 && reopens==1 && baud==9600u && !command_mode);
        const char *diag=strstr((char*)tx,"AT+UNSSL?\r\n");
        const char *change=strstr((char*)tx,"AT+UART_CUR=9600,8,1,0,0\r\n");
        assert(diag && change && diag<change);
        const char *reconnect_query=strstr((char*)tx,"AT+CWRECONNCFG?\r\n");
        const char *autoconnect_query=strstr((char*)tx,"AT+CWAUTOCONN?\r\n");
        assert(reconnect_query && reconnect_query<change);
        assert(autoconnect_query && autoconnect_query<change);
    }
    puts("PASS: pre-reset read-only diagnostics, success/rejection, command-mode fencing, baud restore and wrapping ticks");
#endif
#if defined(RADIO_FIRMWARE_DEBUG) && RADIO_FIRMWARE_DEBUG
    for(unsigned rejected=0;rejected<2;rejected++){
        reset();baud=115200u;ssl_query_error=rejected;
        RadioBootBegin(&t,RADIO_BOOT_BAUD,65500u,0u,9600u,0);run(&t,65500u,2000u);
        assert(t.result==UZENET_BOOT_OK && diag_queries==1 && diag_bytes>0 && reopens==1);
        const char *query=strstr((char*)tx,"AT+UNDIAG?\r\n");
        const char *change=strstr((char*)tx,"AT+UART_CUR=9600,8,1,0,0\r\n");
        assert(query && change && query<change);
    }
    puts("PASS: firmware diagnostics collected nonblocking before baud handoff; absent/error firmware remains usable");
#endif
    /* Why a saved link did not answer, asked in command mode after the escape:
     * no Wi-Fi IP, no saved link, or both present (resume as before). The
     * ESP echoes commands; "+CIPSTATUS:0,..." must not overwrite STATUS. */
    static const struct {char status,mode;uint8_t echo;uint8_t result;unsigned sends;} cases[]={
        {'5','1',1u,UZENET_BOOT_NO_WIFI,0u},{'0','0',0u,UZENET_BOOT_NO_WIFI,0u},
        {'1','1',1u,UZENET_BOOT_NO_WIFI,0u},{'2','0',1u,UZENET_BOOT_NOT_SET_UP,0u},
        {'4','0',0u,UZENET_BOOT_NOT_SET_UP,0u},{'3','1',1u,UZENET_BOOT_OK,1u},
        {'2','1',1u,UZENET_BOOT_OK,1u},{'2',0,1u,UZENET_BOOT_OK,1u},{0,'0',0u,UZENET_BOOT_NOT_SET_UP,0u},
        {0,0,1u,UZENET_BOOT_OK,1u}};
    for(unsigned i=0;i<sizeof(cases)/sizeof(*cases);++i){
        reset();memset(tx,0,sizeof(tx));command_mode=1u;wifi_status=cases[i].status;cip_mode=cases[i].mode;echo=cases[i].echo;
        RadioBootBegin(&t,RADIO_BOOT_RESUME,65500u,0u,0u,0);run(&t,65500u,2000u);
        assert(t.result==cases[i].result && send_attempts==cases[i].sends);
        assert(status_queries==1u && mode_queries==1u);
        const char *status=strstr((char*)tx,"AT+CIPSTATUS\r\n"),*mode=strstr((char*)tx,"AT+CIPMODE?\r\n");
        const char *features=strstr((char*)tx,"AT+F=3FFE\r\n");
        assert(status && mode && status<mode && (!features || mode<features));
        assert(!!features==(cases[i].result==UZENET_BOOT_OK));
    }
    /* A silent status query does not stall the resume. */
    reset();command_mode=1u;status_silent=1u;
    RadioBootBegin(&t,RADIO_BOOT_RESUME,0u,0u,0u,0);run(&t,0u,2000u);
    assert(t.result==UZENET_BOOT_OK && status_queries==1u && !mode_queries && send_attempts==1u);
    /* Only the resume path asks; the baud path is unchanged. */
    reset();wifi_status='5';cip_mode='0';
    RadioBootBegin(&t,RADIO_BOOT_BAUD,0u,0u,115200u,0);run(&t,0u,900u);
    assert(t.result==UZENET_BOOT_OK && !status_queries && !mode_queries);
    puts("PASS: resume diagnosis tells no Wi-Fi and no saved link apart, ignores echoes, and resumes when unclear");
    puts("PASS: cooperative bootstrap, frame wrap, delayed saved-TLS resume, bounded rejection retries, baud reject, deadlines and TX backpressure");
}
