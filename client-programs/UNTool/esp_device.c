#include "esp_device.h"
#include "esp_at_cmd.h"
#include "esp_coproc_ctl.h"
#include "platform_uart.h"
#include "uzenet_config.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>

/* All functions live in the bundled helper, keeping the main ROM unchanged. */
static u8 __attribute__((noinline)) store_query(u8* old){
    char line[24]; u8 n=0,found=0;
    EspUartFlushRx(); EspUartWrite_P(PSTR("AT+SYSSTORE?\r\n"));
    for(u16 frame=0;frame<180;frame++){
        s16 rr;
        while((rr=EspUartGet())>=0){
            u8 c=(u8)rr;
            if(c=='\r') continue;
            if(c=='\n'){
                line[n]=0;
                if(!strncmp_P(line,PSTR("+SYSSTORE:"),10) && n==11 && (line[10]=='0' || line[10]=='1')){
                    *old=line[10]-'0'; found=1;
                }
                if(!strcmp_P(line,PSTR("OK"))) return found;
                if(!strcmp_P(line,PSTR("ERROR"))) return 0;
                n=0;
            }else if(n<sizeof(line)-1) line[n++]=c;
        }
        WaitVsync(1);
    }
    return 0;
}

/* Discarded AT replies go in the caller's result: restore() would otherwise
 * hold a second 77-byte result beneath close_socket(). */
static u8 close_socket_into(EspAtResult* r){ return EspAtRun_P(PSTR("AT+CIPCLOSE"),90,r); }
static u8 close_socket(void){ EspAtResult r; return close_socket_into(&r); }
static u8 restore(u8 old){
    EspAtResult r; (void)close_socket_into(&r);
    return EspAtRun_P(old?PSTR("AT+SYSSTORE=1"):PSTR("AT+SYSSTORE=0"),120,&r);
}

u8 EspDeviceTransientBegin(u8* old_store){
    EspAtResult r;
    if(!EspAtEnsureCommandMode() || !store_query(old_store)) return 0;
    if(EspAtRun_P(PSTR("AT+SYSSTORE=0"),120,&r)) return 1;
    (void)restore(*old_store); return 0;
}
u8 EspDeviceTransientEnd(u8 old_store){ return restore(old_store); }

static u8 __attribute__((noinline)) configure(const char* host,u8 mutual){
    EspAtResult r; char cmd[56];
    if(!EspAtRun_P(PSTR("AT+SYSSTORE=0"),120,&r)) return 0;
    (void)close_socket_into(&r);
    if(!EspAtRun_P(PSTR("AT+CIPMUX=0"),120,&r) ||
       !EspAtRun_P(PSTR("AT+CIPMODE=0"),120,&r) ||
       !EspAtRun_P(PSTR("AT+CIPDINFO=0"),120,&r) ||
       !EspAtRun_P(mutual?PSTR("AT+CIPSSLCCONF=3,0,1"):PSTR("AT+CIPSSLCCONF=2,0,0"),120,&r)) return 0;
    sprintf_P(cmd,PSTR("AT+CIPSSLCCN=\"%s\""),host);
    if(!EspAtRun(cmd,120,&r)) return 0;
    sprintf_P(cmd,PSTR("AT+CIPSSLCSNI=\"%s\""),host);
    return EspAtRun(cmd,120,&r);
}

static u8 __attribute__((noinline)) connect(const char* host,u16 port){
    EspAtResult r; char cmd[60];
    sprintf_P(cmd,PSTR("AT+CIPSTART=\"SSL\",\"%s\",%u"),host,port);
    return EspAtRunRaw(cmd,1800,&r) && (r.tcp_connected&1) &&
        EspAtRun_P(PSTR("AT+CIPSTATUS"),120,&r) && r.ssl_link;
}

static u8 tcp_connect(const char* host,u16 port){
    EspAtResult r; char cmd[60];
    sprintf_P(cmd,PSTR("AT+CIPSTART=\"TCP\",\"%s\",%u"),host,port);
    return EspAtRunRaw(cmd,1800,&r) && (r.tcp_connected&1) &&
        EspAtRun_P(PSTR("AT+CIPSTATUS"),120,&r) && (r.tcp_connected&2);
}

static u8 prompt_wait(void){
    for(u16 frame=0;frame<180;frame++){
        s16 rr; while((rr=EspUartGet())>=0) if(rr=='>') return 1;
        WaitVsync(1);
    }
    return 0;
}

static u8 prompt(void){
    EspUartFlushRx(); EspUartWrite_P(PSTR("AT+CIPSEND=9\r\n"));
    return prompt_wait();
}

static u8 prompt_len(u8 n){
    EspUartFlushRx(); EspUartWrite_P(PSTR("AT+CIPSEND="));
    if(n>=10) EspUartPut((u8)('0'+n/10u));
    EspUartPut((u8)('0'+n%10u));
    EspUartWrite_P(PSTR("\r\n"));
    return prompt_wait();
}

/* Parse only +IPD payload bytes. UART echoes/AT text cannot impersonate a reply;
 * fragments and ready beacons are allowed. Bound both packet and wait lengths. */
static u8 identity_reply(const u8 nonce[8],u8 out[32]){
    static const char ipd[] PROGMEM="+IPD,";
    static const char magic[] PROGMEM="UZID1";
    u8 match=0,state=0,digits=0,reply=0;
    u16 length=0,left=0;
    for(u16 frame=0;frame<600;frame++){
        s16 rr;
        while((rr=EspUartGet())>=0){
            u8 c=(u8)rr;
            if(state==2){
                if(reply<13){
                    u8 expected=reply<5?pgm_read_byte(magic+reply):nonce[reply-5];
                    if(c==expected) reply++;
                    else reply=c=='U'?1:0;
                }else{
                    out[reply++-13]=c;
                    if(reply==45) return 1;
                }
                if(!--left){state=0;match=0;}
            }else if(state==1){
                if(c>='0' && c<='9'){
                    if(++digits>4) return 0;
                    length=length*10+(c-'0');
                    if(length>4096) return 0;
                }else if(c==':' && digits && length){left=length;state=2;}
                else {state=0;match=0;}
            }else{
                if(c==pgm_read_byte(ipd+match)) match++;
                else match=c=='+'?1:0;
                if(match==5){state=1;length=0;digits=0;match=0;}
            }
        }
        WaitVsync(1);
    }
    return 0;
}

EspDeviceResult EspDeviceIdentity(const char* host,const u8 nonce[8],u8 fingerprint[32]){
    EspDeviceResult result=ESP_DEVICE_STATE; u8 old=0;
    if(!UzenetConfigHostValid(host)) return ESP_DEVICE_HOST;
    if(!EspAtEnsureCommandMode()) return ESP_DEVICE_AT;
    if(!store_query(&old)) return result;
    if(!configure(host,1)){result=ESP_DEVICE_CONFIG;goto done;}
    if(!connect(host,34567)){result=ESP_DEVICE_TLS;goto done;}
    if(!prompt()){result=ESP_DEVICE_SEND;goto done;}
    EspUartPut(0x39);
    for(u8 i=0;i<8;i++) EspUartPut(nonce[i]);
    if(!EspUartDrain(180)){result=ESP_DEVICE_SEND;goto done;}
    result=identity_reply(nonce,fingerprint)?ESP_DEVICE_OK:ESP_DEVICE_REPLY;
done:
    if(!restore(old)) result=ESP_DEVICE_RESTORE;
    return result;
}

/* Parse +IPD payload for UN_CMD_ACCOUNT_TZ reply:
 * "UZTZ" + status[1] + offset_le16[2] + zlen[1] + zone[zlen]. */
static u8 __attribute__((noinline)) tz_reply(u8* srv_status,s16* offset_min,
                                             char* zone_out,u8 zone_cap){
    static const char ipd[] PROGMEM="+IPD,";
    static const char magic[] PROGMEM="UZTZ";
    u8 match=0,state=0,digits=0,reply=0,zlen=0,st=0xFF;
    u16 length=0,left=0,off_u=0;
    if(zone_out && zone_cap) zone_out[0]=0;
    for(u16 frame=0;frame<600;frame++){
        s16 rr;
        while((rr=EspUartGet())>=0){
            u8 c=(u8)rr;
            if(state==2){
                if(reply<4){
                    if(c==pgm_read_byte(magic+reply)) reply++;
                    else reply=(c=='U')?1:0;
                }else if(reply==4){ st=c; reply++; }
                else if(reply==5){ off_u=c; reply++; }
                else if(reply==6){ off_u|=(u16)c<<8; reply++; }
                else if(reply==7){
                    zlen=c;
                    if(zlen>64u) return 0;
                    reply++;
                    if(zlen==0u){
                        if(srv_status) *srv_status=st;
                        if(offset_min) *offset_min=(s16)off_u;
                        return 1;
                    }
                }else{
                    u8 idx=(u8)(reply-8u);
                    if(zone_out && zone_cap && (u8)(idx+1u)<zone_cap){
                        zone_out[idx]=(char)c;
                        zone_out[idx+1u]=0;
                    }
                    reply++;
                    if((u8)(reply-8u)==zlen){
                        if(srv_status) *srv_status=st;
                        if(offset_min) *offset_min=(s16)off_u;
                        return 1;
                    }
                }
                if(!--left){state=0;match=0;}
            }else if(state==1){
                if(c>='0' && c<='9'){
                    if(++digits>4) return 0;
                    length=length*10+(c-'0');
                    if(length>4096) return 0;
                }else if(c==':' && digits && length){left=length;state=2;}
                else {state=0;match=0;}
            }else{
                if(c==pgm_read_byte(ipd+match)) match++;
                else match=c=='+'?1:0;
                if(match==5){state=1;length=0;digits=0;match=0;}
            }
        }
        WaitVsync(1);
    }
    return 0;
}

EspDeviceResult __attribute__((noinline)) EspDeviceTimezone(const char* host,u8 set,
                                                            const char* zone_in,
                                                            u8* srv_status,s16* offset_min,
                                                            char* zone_out,u8 zone_cap){
    EspDeviceResult result=ESP_DEVICE_STATE; u8 old=0,zlen=0;
    if(srv_status) *srv_status=0xFF;
    if(offset_min) *offset_min=0;
    if(zone_out && zone_cap) zone_out[0]=0;
    if(set){
        if(!zone_in) return ESP_DEVICE_CONFIG;
        size_t n=strlen(zone_in);
        if(!n || n>64u) return ESP_DEVICE_CONFIG;
        zlen=(u8)n;
    }
    if(!UzenetConfigHostValid(host)) return ESP_DEVICE_HOST;
    if(!EspAtEnsureCommandMode()) return ESP_DEVICE_AT;
    if(!store_query(&old)) return result;
    if(!configure(host,1)){result=ESP_DEVICE_CONFIG;goto done;}
    if(!connect(host,34567)){result=ESP_DEVICE_TLS;goto done;}
    if(!prompt_len((u8)(3u+zlen))){result=ESP_DEVICE_SEND;goto done;}
    EspUartPut(0x3B);
    EspUartPut(set?1u:0u);
    EspUartPut(zlen);
    for(u8 i=0;i<zlen;i++) EspUartPut((u8)zone_in[i]);
    if(!EspUartDrain(180)){result=ESP_DEVICE_SEND;goto done;}
    result=tz_reply(srv_status,offset_min,zone_out,zone_cap)?ESP_DEVICE_OK:ESP_DEVICE_REPLY;
done:
    if(!restore(old)) result=ESP_DEVICE_RESTORE;
    return result;
}

/* Checks before the TLS identity test, in their own frame so their AT result
 * and command buffer are released before EspDeviceIdentity() connects.
 * Returns 1 when the identity test should run. */
/* Runtime TCP test, after DNS: holds no command buffer while it connects. */
static u8 __attribute__((noinline)) diagnostics_tcp(const char* host){
    EspAtResult r; u8 old=0;
    if(!EspDeviceTransientBegin(&old)){
        UI_PRINT(2,10,"Transient state unavailable; TCP/TLS not tested");return 0;
    }
    if(!EspAtRun_P(PSTR("AT+CIPMUX=0"),120,&r) || !EspAtRun_P(PSTR("AT+CIPMODE=0"),120,&r)){
        UI_PRINT(2,10,"TCP transport configuration failed");
        if(!restore(old)) UI_PRINT(2,12,"Restore failed - restart ESP.");
        return 0;
    }
    UI_PRINT(2,9,"Runtime TCP 34567: testing (30s max)");
    u8 tcp=tcp_connect(host,34567);
    (void)close_socket();
    if(!tcp){
        u8 restored=restore(old);
        UI_PRINT(2,10,"DNS passed; runtime TCP 34567 not verified");
        UI_PRINT(2,12,"TLS not tested; check network / server port");
        if(!restored) UI_PRINT(2,14,"Restore failed - restart ESP.");
        return 0;
    }
    UI_PRINT(2,9,"Runtime TCP 34567: reachable");
    if(!restore(old)){
        UI_PRINT(2,11,"Restore failed - restart ESP.");return 0;
    }
    return 1;
}

static u8 __attribute__((noinline)) diagnostics_checks(const char* host){
    EspAtResult r; char cmd[72];
    if(!EspAtEnsureCommandMode()){
        UI_PRINT(2,5,"ESP: no AT reply");
        UI_PRINT(2,8,"Check power/reset/UART wiring.");
        UI_PRINT(2,10,"Tools: Probe AT Baud"); return 0;
    }
    UI_PRINT(2,4,"ESP: AT responding");
    if(!EspAtFirmwareCurrent()){
        UI_PRINT(2,6,"Firmware: unsupported / unreadable");
        UI_PRINT(2,8,"Use Install Uzenet FW."); return 0;
    }
    UI_PRINT(2,5,"Firmware: compatible");
    if(!EspAtWifiConnected()){
        UI_PRINT(2,7,"WiFi: no station IP");
        UI_PRINT(2,9,"Use WiFi setup; check AP and password."); return 0;
    }
    UI_PRINT(2,6,"WiFi: station IP acquired");
    char utc[6];
    if(!EspCoprocClock(utc))
        UI_PRINT(2,7,"Clock: query failed");
    else if(!utc[0]) UI_PRINT(2,7,"Clock: not synchronized - wait for NTP");
    else UI_PRINT(2,7,"Clock: plausible UTC");
    if(!UzenetConfigHostValid(host)){
        UI_PRINT(2,9,"Invalid host: Preferred server"); return 0;
    }
    sprintf_P(cmd,PSTR("AT+CIPDOMAIN=\"%s\""),host);
    if(!EspAtRunRaw(cmd,600,&r) || !r.dns_valid){
        UI_PRINT(2,9,"DNS: failed / unsupported");
        UI_PRINT(2,11,"Check host, DNS and Internet."); return 0;
    }
    UI_PRINT(2,8,"DNS: server resolved");
    return 1;
}

void EspDeviceDiagnostics(const char* host){
    char fingerprint[32];
    static const u8 nonce[8]={'U','N','D','I','A','G','0','1'};
    UiClear(); UI_PRINT(2,2,"ESP DIAGNOSTICS");
    if(!diagnostics_checks(host) || !diagnostics_tcp(host)) goto done;
    UI_PRINT(2,10,"Testing runtime mutual TLS / Room proof");
    EspDeviceResult result=EspDeviceIdentity(host,nonce,(u8*)fingerprint);
    if(result==ESP_DEVICE_OK){
        UI_PRINT(2,12,"Runtime TLS: certificate accepted");
        UI_PRINT(2,14,"Room identity reply verified.");
    }else if(result==ESP_DEVICE_REPLY){
        UI_PRINT(2,12,"Runtime TLS: acceptance unconfirmed");
        UI_PRINT(2,14,"Check Room, account and permissions.");
    }else if(result==ESP_DEVICE_RESTORE){
        UI_PRINT(2,12,"Restore failed - restart ESP.");
    }else if(result==ESP_DEVICE_CONFIG || result==ESP_DEVICE_STATE || result==ESP_DEVICE_AT){
        UI_PRINT(2,12,"Runtime TLS not tested: AT/configuration failed");
    }else if(result==ESP_DEVICE_SEND){
        UI_PRINT(2,12,"TLS socket present; UART send failed");
    }else{
        UI_PRINT(2,12,"TCP passed; runtime TLS not established");
        UI_PRINT(2,14,"Cause unverified; inspect clock / TLS / server");
    }
done:
    UI_PRINT(2,18,"PKI and saved link unchanged.");
    UI_PRINT(2,20,"Restart ESP to resume saved link.");
    UI_PRINT(2,22,"(A)[1] Back"); InputWaitA();
}
