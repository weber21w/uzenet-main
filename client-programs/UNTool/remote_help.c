#include "vsync_ticks.h"
#include "flash_text.h"
#include "remote_help.h"
#include "remote_help_state.h"
#include "../../uzenet-common/remote_help.h"
#include "diagnostics.h"
#include "esp_at_cmd.h"
#include "esp_cfg.h"
#include "esp_app_update.h"
#include "esp_hw.h"
#include "platform_uart.h"
#include "uzenet_assoc.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "untool_version.h"
#include "esp_mode.h"
#include <stdio.h>
#include <string.h>
static HelpState saved;
static u8 enabled,leave,replied,monitor;
static u16 last_tick,fraction;
static u16 ticks(void){return VsyncTicks();}
/* Local runtime countdown is conservative. Across reset, server time is the
 * authority: RESUME cannot create a session or change its absolute expiry. */
static void idle(u8 keys){
    u16 now=ticks(),delta=(u16)(now-last_tick);last_tick=now;
    if(enabled){
        u32 elapsed=(u32)fraction+delta;u16 seconds=elapsed/60;fraction=elapsed%60;
        if(seconds){
            saved.remaining=seconds>=saved.remaining?0:saved.remaining-seconds;
            if(!saved.remaining){leave=3;HelpStateClear();}else if(leave!=1)HelpStateWrite(&saved);
        }
    }
    if(keys){u16 key=InputMenu();if(key&BTN_B){leave=1;HelpStateClear();}else if((key&BTN_X)&&!leave)leave=2;}
}
void EspAtForegroundIdle(void){if(monitor)idle(1);}
static void working(u16 start){
    char text[76];u16 age=(u16)(ticks()-start);
    snprintf_P(text,sizeof(text),PSTR("Working %c %us  (B)[2] End Remote Help  (X)[3] Tools    "),"|/-\\"[(age/15)&3],age/60);
    UiPrint(2,20,text);
}
static u32 get32(const u8 *p){u32 v=0;for(u8 n=0;n<4;n++)v|=(u32)p[n]<<(8*n);return v;}
static void put32(u8 *p,u32 n){for(u8 i=0;i<4;i++)p[i]=(u8)(n>>(i*8));}
static u8 exchange(u8 op,const u8 *data,u8 length,u8 cancel){
    replied=0;const u8 prefix[4]={UH_COMMAND,'U','H',2};
    for(u8 n=0;n<4;n++)EspUartPut(prefix[n]);
    EspUartPut(op);EspUartPut(length);
    for(u8 n=0;n<length;n++)EspUartPut(data[n]);
    u16 start=ticks();u8 state=0,reply[UH_V2_REPLY_BYTES-3],used=0;
    while((u16)(ticks()-start)<360){
        idle(cancel);if(cancel&&leave)return UH_UNAVAILABLE;
        s16 v=EspUartGet();if(v<0){working(start);WaitVsync(1);continue;}
        u8 c=(u8)v;
        if(state<3){if(c==(state==0?'U':state==1?'H':2))state++;else state=c=='U'?1:0;continue;}
        reply[used++]=c;if(used!=sizeof(reply))continue;state=used=0;
        u8 status=reply[0];if(status>UH_STALE||reply[15]!=op)continue;
        /* A missing/unauthorized session returns CLOSED with an empty label. */
        u8 empty=1;for(u8 n=1;n<9;n++)if(reply[n])empty=0;
        if(saved.code[0]&&memcmp(saved.code,reply+1,8)&&!(status==UH_CLOSED&&empty))continue;
        if(op==UH_CLOSE&&status<UH_CLOSED)continue; /* A preceding ACK may be in flight. */
        if(status<UH_CLOSED){
            u8 valid=1;for(u8 n=1;n<9;n++)if(!((reply[n]>='0'&&reply[n]<='9')||(reply[n]>='A'&&reply[n]<='F')))valid=0;
            u32 expiry=get32(reply+9);u16 remaining=(u16)reply[13]|(u16)reply[14]<<8;
            if(!valid||!expiry||!remaining||remaining>UH_SECONDS||(saved.expires&&expiry!=saved.expires)){replied=1;return UH_INVALID;}
            memcpy(saved.code,reply+1,8);saved.code[8]=0;saved.expires=expiry;saved.remaining=remaining;
            last_tick=ticks();fraction=0;
            if(leave!=1&&leave!=3){HelpStateWrite(&saved);enabled=1;}
        }
        replied=1;return status;
    }
    return UH_UNAVAILABLE;
}
static void display(u8 status,u8 limited){
    char line[72];snprintf_P(line,sizeof(line),PSTR("Support code: %s"),saved.code);UiPrint(2,7,line);
    UiPrint_P(2,9,status==UH_CLAIMED?PSTR("Administrator claimed session          "):PSTR("Waiting for administrator              "));
    snprintf_P(line,sizeof(line),PSTR("Original session: %us remaining; startup trace %u    "),saved.remaining,saved.uploaded);UiPrint(2,11,line);
    if(limited)UI_PRINT(2,13,"Trace capacity reached; link checks continue.");
}
static void pause_retry(void){
    u16 start=ticks();while(!leave&&(u16)(ticks()-start)<120){idle(1);working(start);WaitVsync(1);}
}
static u8 restore_at(u8 uncertain){
    u8 ok=EspAtExitPassthrough();if(ok&&uncertain){EspAtResult r;EspAtRun_P(PSTR("AT+CIPCLOSE"),120,&r);}return ok;
}
void __attribute__((noinline)) RemoteHelpRun(void){
    monitor=0;enabled=HelpStateRead(&saved);leave=0;fraction=0;last_tick=ticks();
    if(!enabled){
        memset(&saved,0,sizeof(saved));
        UI_LOG_CLEAR("Request Remote Help");
        UI_LOG_ADD("Share startup trace and live TLS timing with server admins.");
        UI_LOG_ADD("Command classes/results only; no passwords or UART text.");
        UI_LOG_ADD("Original 10-minute expiry survives resets and reconnects.");
        UI_LOG_ADD("(A)[1] Enable help   (B)[2] Cancel");
        if(!(InputChooseAB()&BTN_A))return;
    }
    while(InputPad()&(BTN_A|BTN_B|BTN_X))WaitVsync(1);
    monitor=1;esp_time_enabled=0;u8 reset_next=0,failures=0,limited=0,connected=0,status=UH_UNAVAILABLE,command=1;
    for(;;){
        UiClear();UI_PRINT(2,1,UNTOOL_TITLE);UI_PRINT(2,3,"Remote Help: read-only");
        UI_PRINT(2,5,"Reconnecting saved TLS; original expiry retained.");
        UI_PRINT(2,17,"(B)[2] End Remote Help   (X)[3] Tools - keep enabled");
        idle(1);if(leave)break;
        if(reset_next){EspHwResetNormal();EspUartReopen(9600UL);reset_next=0;}
        u8 at=EspAtEnsureCommandMode();idle(1);if(leave)break;
        u8 current=at&&EspAtFirmwareCurrent();idle(1);if(leave)break;
        if(!current){
            if(!enabled)break;
            if(++failures>=10){reset_next=1;failures=0;}pause_retry();continue;
        }
        u32 firmware=EspFirmwareBuild();
        u8 ssl=UzenetResumeBootSsl();idle(1);if(leave){if(ssl==1)command=restore_at(0);break;}
        if(ssl!=1){
            if(!enabled)break;
            if(++failures>=20){reset_next=1;failures=0;}pause_retry();continue;
        }
        connected=1;ESP_MODE(ESP_MODE_TUNNEL);EspUartFlushRx();
        u8 data[8];put32(data,UNTOOL_BUILD);put32(data+4,firmware);
        status=exchange(enabled?UH_RESUME:UH_BEGIN,enabled?(const u8*)saved.code:data,8,1);
        if(status<UH_CLOSED){
            failures=0;
            while(status<UH_CLOSED&&!leave){
                display(status,limited);
                if(!limited&&saved.uploaded<DiagCount()){
                    if(!DiagRead(saved.uploaded,data)){saved.uploaded++;HelpStateWrite(&saved);continue;}
                    status=exchange(UH_TRACE,data,8,1);
                    if(status<UH_CLOSED){saved.uploaded++;HelpStateWrite(&saved);}continue;
                }
                pause_retry();if(leave)break;
                u16 begin=ticks();status=exchange(UH_POLL,0,0,1);if(status>=UH_CLOSED)break;
                if(!limited){
                    u16 elapsed=(u16)(ticks()-begin),now=ticks();memset(data,0,8);data[0]=(u8)now;data[1]=(u8)(now>>8);data[2]=5;
                    data[5]=(u8)elapsed;data[6]=(u8)(elapsed>>8);for(u8 n=0;n<7;n++)data[7]^=data[n];status=exchange(UH_TRACE,data,8,1);
                }
            }
        }
        if(leave)break;
        if(replied&&(status==UH_CLOSED||status==UH_EXPIRED||status==UH_STALE||status==UH_INVALID)){
            HelpStateClear();enabled=0;connected=0;command=restore_at(status==UH_INVALID);break;
        }
        if(!enabled){
            if(!replied)exchange(UH_CLOSE,0,0,0);
            command=restore_at(!replied);connected=0;break;
        }
        if(status==UH_LIMIT&&replied)limited=1;
        /* Loss and DETACH never send CLOSE or clear consent. Reboot only the
         * ESP runtime to trigger its saved TLS autoconnect, not a new signup. */
        command=restore_at(!replied);connected=0;reset_next=1;pause_retry();
    }
    if(leave){
        u8 acknowledged=0;
        if(connected){u8 result=exchange(leave==2?UH_DETACH:UH_CLOSE,0,0,0);acknowledged=replied&&(result<UH_CLOSED||result==UH_CLOSED||result==UH_EXPIRED);command=restore_at(!acknowledged);}
        if(leave==2){monitor=0;if(enabled&&saved.remaining){saved.tools_return=1;HelpStateWrite(&saved);}return;}
        HelpStateClear();
    }
    monitor=0;UI_LOG_CLEAR("Remote Help ended");
    if(leave==1)UI_LOG_ADD("End Remote Help selected; automatic resume disabled.");
    else if(leave==3||status==UH_EXPIRED)UI_LOG_ADD("Original session expired; automatic resume disabled.");
    else if(status==UH_CLOSED||status==UH_STALE)UI_LOG_ADD("Session ended by server; automatic resume disabled.");
    else UI_LOG_ADD("Support unavailable; check saved TLS and server support.");
    if(!command)UI_LOG_ADD("AT restore failed; MAIN SCREEN resets ESP.");
    UiLogWait();
}
