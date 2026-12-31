#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../esp_device.c"

static u8 rx[512],tx[80],nonce[8]={0,1,2,3,4,5,6,7};
static u16 rx_len,rx_at;
static char command[80],screen[24][87];
static u8 command_len,tx_len,tx_want,sending,store_mode,original_store,mode;
static u8 dns_empty,tcp_empty,tls_empty;
static u8 at_ok,firmware_ok,wifi_ok,clock_ok,dns_ok,query_ok,config_ok;
static u8 tls_ok,prompt_ok,reply_kind,drain_ok,restore_ok,enroll_ok,tcp_ok;
static u8 tz_srv_status;
static s16 tz_srv_offset;
static const char* tz_srv_zone;
static unsigned frames,commands,tls_attempts,waits,writes;

static void feed(const void* data,unsigned len){assert(rx_len+len<=sizeof(rx));memcpy(rx+rx_len,data,len);rx_len+=len;}
static void text(const char* s){feed(s,strlen(s));}
static void packet(const u8* data,u16 len){char h[24];sprintf(h,"+IPD,%u:",len);text(h);feed(data,len);}
static void queue_reply(void){
    if(tx[0]==0x3B){
        u8 r[8+64];u8 zl=(u8)(tz_srv_zone?strlen(tz_srv_zone):0);
        memcpy(r,"UZTZ",4);r[4]=tz_srv_status;
        r[5]=(u8)((u16)tz_srv_offset&0xFFu);r[6]=(u8)(((u16)tz_srv_offset>>8)&0xFFu);
        r[7]=zl;if(zl) memcpy(r+8,tz_srv_zone,zl);
        u16 tot=(u16)(8u+zl);
        if(reply_kind==2){packet(r,5);return;}
        packet((const u8*)"!M\0\0",4);
        packet(r,6);packet(r+6,(u16)(tot-6u));
        return;
    }
    u8 reply[45];memcpy(reply,"UZID1",5);memcpy(reply+5,tx+1,8);memset(reply+13,0xA5,32);
    if(reply_kind==1) reply[5]^=1;
    if(reply_kind==2){packet(reply,24);return;}
    if(reply_kind==3){feed(reply,45);return;}
    if(reply_kind==4){text("+IPD,4097:");return;}
    if(reply_kind==5){reply[5]^=1;packet(reply,45);reply[5]^=1;}
    packet((const u8*)"!M\0\0",4);
    packet(reply,7);packet(reply+7,38);
}
u8 UzenetConfigHostValid(const char* host){return host && !strcmp(host,"uzenet.us");}
u8 EspAtEnsureCommandMode(void){return at_ok;}
u8 EspAtFirmwareCurrent(void){return firmware_ok;}
u8 EspAtWifiConnected(void){return wifi_ok;}
u8 EspCoprocClock(char t[6]){t[0]=0;if(clock_ok==1)strcpy(t,"12:34");return clock_ok<2;}
u8 EspAtRunRaw(const char* cmd,u16 timeout,EspAtResult* r){
    (void)timeout;commands++;memset(r,0,sizeof(*r));
    assert(!strstr(cmd,"SYSFLASH") && !strstr(cmd,"UART_DEF") && !strstr(cmd,"SAVETRANSLINK"));
    if(!strcmp(cmd,"AT+SYSSTORE=0")){store_mode=0;writes++;return 1;}
    if(!strcmp(cmd,"AT+SYSSTORE=1")){if(!restore_ok)return 0;store_mode=1;return 1;}
    if(!strcmp(cmd,"AT+CIPCLOSE")){sending=0;return 1;}
    if(strstr(cmd,"AT+CIPDOMAIN=")){r->dns_valid=dns_ok&&!dns_empty;return dns_ok;}
    if(!strcmp(cmd,"AT+CIPSTATUS")){r->tcp_connected=2;r->ssl_link=mode==3;return 1;}
    assert(store_mode==0); /* No SSL or socket configuration may be persisted. */
    if(strstr(cmd,"AT+CIPSSLCCONF=")){mode=strstr(cmd,"=3,")?3:2;}
    if(strstr(cmd,"AT+CIPSTART=")){
        if(strstr(cmd,"\"TCP\"")){r->tcp_connected=tcp_ok&&!tcp_empty;return tcp_ok;}
        r->tcp_connected=tls_ok&&!tls_empty;
        tls_attempts++;
        return strstr(cmd,",34567")?tls_ok:enroll_ok;
    }
    return config_ok;
}
u8 EspAtRun(const char* cmd,u16 timeout,EspAtResult* r){return EspAtRunRaw(cmd,timeout,r);}
u8 EspAtRun_P(PGM_P cmd,u16 timeout,EspAtResult* r){return EspAtRunRaw(cmd,timeout,r);}
void EspUartFlushRx(void){rx_len=rx_at=0;}
s16 EspUartGet(void){return rx_at<rx_len?rx[rx_at++]:-1;}
void EspUartPut(u8 c){
    if(sending){
        assert(tx_len<sizeof(tx));tx[tx_len++]=c;
        if(tx_len==tx_want){
            assert((tx[0]==0x39 || tx[0]==0x3B) && mode==3);
            sending=0;queue_reply();
        }
        return;
    }
    if(c=='\r')return;
    if(c!='\n'){assert(command_len<sizeof(command)-1);command[command_len++]=c;return;}
    command[command_len]=0;command_len=0;
    if(!strcmp(command,"AT+SYSSTORE?")){
        if(query_ok){text(store_mode?"+SYSSTORE:1\r\nOK\r\n":"+SYSSTORE:0\r\nOK\r\n");}
        else text("ERROR\r\n");
    }else{
        unsigned n=0;
        assert(sscanf(command,"AT+CIPSEND=%u",&n)==1 && n>=3 && n<=67);
        if(prompt_ok){text(">");sending=1;tx_len=0;tx_want=(u8)n;}
        else text("ERROR\r\n");
    }
}
void EspUartWrite(const char* s){while(*s)EspUartPut((u8)*s++);}
void EspUartWrite_P(PGM_P s){while(*s)EspUartPut(*s++);}
u8 EspUartDrain(u16 timeout){(void)timeout;return drain_ok;}
void WaitVsync(int n){frames+=n;assert(frames<10000);}
void UiClear(void){memset(screen,0,sizeof(screen));}
void UiPrint_P(u8 x,u8 y,PGM_P text){(void)x;assert(y<24 && strlen(text)<87);strcpy(screen[y],text);}
void InputWaitA(void){waits++;}
static u8 shown(const char* text){for(u8 i=0;i<24;i++)if(strstr(screen[i],text))return 1;return 0;}
static void reset(void){
    dns_empty=tcp_empty=tls_empty=0;
    rx_len=rx_at=command_len=tx_len=sending=mode=reply_kind=0;
    at_ok=firmware_ok=wifi_ok=clock_ok=dns_ok=query_ok=config_ok=1;
    tls_ok=prompt_ok=drain_ok=restore_ok=enroll_ok=tcp_ok=1;
    store_mode=original_store=1;frames=commands=tls_attempts=waits=writes=0;UiClear();
}
static EspDeviceResult probe(void){
    u8 fingerprint[32];memset(fingerprint,0,sizeof(fingerprint));
    EspDeviceResult result=EspDeviceIdentity("uzenet.us",nonce,fingerprint);
    if(result==ESP_DEVICE_OK)for(u8 i=0;i<32;i++)assert(fingerprint[i]==0xA5);
    if(restore_ok)assert(store_mode==original_store);
    return result;
}
int main(void){
    reset();assert(probe()==ESP_DEVICE_OK && tls_attempts==1);
    reset();store_mode=original_store=0;assert(probe()==ESP_DEVICE_OK);
    reset();reply_kind=5;assert(probe()==ESP_DEVICE_OK);
    for(u8 i=1;i<=4;i++){reset();reply_kind=i;assert(probe()==ESP_DEVICE_REPLY);}
    reset();at_ok=0;assert(probe()==ESP_DEVICE_AT && !writes);
    reset();query_ok=0;assert(probe()==ESP_DEVICE_STATE && !writes);
    reset();config_ok=0;assert(probe()==ESP_DEVICE_CONFIG);
    reset();tls_ok=0;assert(probe()==ESP_DEVICE_TLS);
    reset();prompt_ok=0;assert(probe()==ESP_DEVICE_SEND);
    reset();drain_ok=0;assert(probe()==ESP_DEVICE_SEND);
    reset();restore_ok=0;assert(probe()==ESP_DEVICE_RESTORE);
    reset();u8 hash[32];assert(EspDeviceIdentity("bad host",nonce,hash)==ESP_DEVICE_HOST && !commands);
    reset();EspDeviceDiagnostics("uzenet.us");assert(shown("certificate accepted") && waits==1);
    reset();at_ok=0;EspDeviceDiagnostics("uzenet.us");assert(shown("power/reset") && !writes);
    reset();firmware_ok=0;EspDeviceDiagnostics("uzenet.us");assert(shown("Install Uzenet FW") && !writes);
    reset();wifi_ok=0;EspDeviceDiagnostics("uzenet.us");assert(shown("WiFi setup") && !writes);
    reset();dns_ok=0;EspDeviceDiagnostics("uzenet.us");assert(shown("DNS: failed") && !writes);
    reset();dns_empty=1;EspDeviceDiagnostics("uzenet.us");assert(shown("DNS: failed")&&!writes);
    reset();tcp_empty=1;EspDeviceDiagnostics("uzenet.us");assert(shown("runtime TCP 34567 not verified")&&!tls_attempts);
    reset();tls_empty=1;assert(probe()==ESP_DEVICE_TLS);
    reset();clock_ok=0;EspDeviceDiagnostics("uzenet.us");assert(shown("not synchronized"));
    reset();clock_ok=2;EspDeviceDiagnostics("uzenet.us");assert(shown("Clock: query failed"));
    reset();tcp_ok=0;EspDeviceDiagnostics("uzenet.us");assert(shown("runtime TCP 34567 not verified") && !tls_attempts);
    reset();enroll_ok=0;EspDeviceDiagnostics("uzenet.us");assert(shown("certificate accepted") && tls_attempts==1);
    reset();tls_ok=0;EspDeviceDiagnostics("uzenet.us");assert(shown("TCP passed; runtime TLS not established"));
    reset();reply_kind=1;EspDeviceDiagnostics("uzenet.us");assert(shown("acceptance unconfirmed"));
    /* Authenticated mTLS timezone GET/SET (registered + guest certs). */
    {
        u8 st=0xFF;s16 off=0;char z[40];
        reset();tz_srv_status=0;tz_srv_offset=0;tz_srv_zone="UTC";
        assert(EspDeviceTimezone("uzenet.us",0,0,&st,&off,z,sizeof(z))==ESP_DEVICE_OK);
        assert(tx[0]==0x3B && tx[1]==0 && tx[2]==0 && st==0 && off==0 && !strcmp(z,"UTC") && store_mode==1);
        reset();tz_srv_status=0;tz_srv_offset=-360;tz_srv_zone="America/Chicago";
        assert(EspDeviceTimezone("uzenet.us",1,"America/Chicago",&st,&off,z,sizeof(z))==ESP_DEVICE_OK);
        assert(tx[0]==0x3B && tx[1]==1 && tx[2]==15 && !memcmp(tx+3,"America/Chicago",15));
        assert(st==0 && off==-360 && !strcmp(z,"America/Chicago") && store_mode==1);
        reset();tz_srv_status=1;tz_srv_offset=0;tz_srv_zone="";
        assert(EspDeviceTimezone("uzenet.us",1,"Invalid/Zone",&st,&off,z,sizeof(z))==ESP_DEVICE_OK);
        assert(st==1 && off==0 && z[0]==0 && store_mode==1);
        reset();reply_kind=2;tz_srv_status=0;tz_srv_offset=0;tz_srv_zone="UTC";
        assert(EspDeviceTimezone("uzenet.us",0,0,&st,&off,z,sizeof(z))==ESP_DEVICE_REPLY);
        reset();assert(EspDeviceTimezone("uzenet.us",1,"",&st,&off,z,sizeof(z))==ESP_DEVICE_CONFIG && !commands);
        reset();assert(EspDeviceTimezone("bad host",0,0,&st,&off,z,sizeof(z))==ESP_DEVICE_HOST && !commands);
    }
    puts("PASS: nonce-bound identity & mTLS timezone over bounded +IPD, wrong/stale/truncated replies, stage-specific diagnostics and SYSSTORE restoration");
}
