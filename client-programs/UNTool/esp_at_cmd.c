#include "esp_target.h"
#include "ip_address.h"
#include "input_keyboard.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "esp_cfg.h"
#include "esp_at_escape.h"
#include "uzenet_config.h"
#include "esp_mode.h"
#include "diag_hook.h"
#include "ui_log.h"
#include "flash_text.h"
#include <string.h>
#include <stdio.h>


void (*esp_apply_progress)(PGM_P text);
u8 esp_time_enabled;
char esp_at_version[32];
static u8 capture_version,capture_wifi;
static char* capture_ssid;
static u8 ssid_valid,ssid_state;
char esp_time_utc[6];
char esp_wifi_ip[16],esp_wifi_ip6[40],esp_wifi_mac[18];
u8 esp_wifi_families,esp_tls_family;

static void parse_time(const char* line,char* time){
    /* ESP-AT asctime: +CIPSNTPTIME:Tue Oct 20 23:42:01 2026.
     * Reject the unsynchronized 1970 clock, malformed and truncated replies. */
    if(strlen(line)!=37 || strncmp_P(line,PSTR("+CIPSNTPTIME:"),13)) return;
    const char* t=line+24;
    for(u8 i=0;i<13;i++){
        if(i==2||i==5){if(t[i]!=':') return;}
        else if(i==8){if(t[i]!=' ') return;}
        else if(t[i]<'0'||t[i]>'9') return;
    }
    if(t[0]>'2'||(t[0]=='2'&&t[1]>'3')||t[3]>'5'||t[6]>'5'||
       t[9]!='2'||t[10]!='0'||t[11]<'2') return;
    memcpy(time,t,5); time[5]=0;
}

/* ENROLL builds this file with ESP_AT_ENROLL (esp_at_cmd_enroll.o): it
 * never pings or reads the saved-link mode, and its flash is full. */
#ifndef ESP_AT_ENROLL
char esp_unlink[2];
u8 esp_bl6_presence=2,esp_bl6_shell=2;
static void parse_ping(const char* line,EspAtResult* r){
    if(strlen(line)>11 || strncmp_P(line,PSTR("+PING:"),6)) return;
    line+=6;
    if(!*line) return;
    u16 ms=0;
    do{
        u8 digit=(u8)(*line++-'0');
        if(digit>9 || ms>6553 || (ms==6553 && digit>5)) return;
        ms=ms*10+digit;
    }while(*line);
    r->ping_ms=ms;r->ping_valid=1;
}
#endif

static void parse_mac(const char* line){
    if(!capture_wifi||strncmp_P(line,PSTR("+CIFSR:STAMAC,\""),15)||strlen(line)!=33||line[32]!='"')return;
    const char* p=line+15;u8 nonzero=0;
    for(u8 i=0;i<17;i++){
        char c=p[i];
        if(i%3==2){if(c!=':')return;}
        else{if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return;if(c!='0')nonzero=1;}
    }
    if(nonzero){memcpy(esp_wifi_mac,p,17);esp_wifi_mac[17]=0;}
}

static void parse_ssid(const char* line){
    if(!capture_ssid)return;
    const char* p;
    u8 state=255,n=0;
    if(!strncmp_P(line,PSTR("+CWSTATE:"),9) && line[9]>='0' && line[9]<='4' && line[10]==','){
        state=line[9]-'0';p=line+11;
    }else if(!strncmp_P(line,PSTR("+CWJAP_DEF:"),11))p=line+11;
    else return;
    ssid_valid=0;
    if(*p++!='"')return;
    while(*p && *p!='"'){
        char c=*p++;
        if(c=='\\'){if(!*p)return;c=*p++;}
        if(n==32 || (u8)c<32 || (u8)c>126)return;
        capture_ssid[n++]=c;
    }
    if(*p++!='"' || (state!=255?*p!=0:*p!=','))return;
    capture_ssid[n]=0;ssid_state=state;ssid_valid=1;
}

/* Address text is wanted by EspAtWifiConnected alone. Keeping it out of
 * EspAtResult saves 56 bytes in every frame that holds an AT result. */
typedef struct{char ip[16],ip6[40];} AtAddresses;
static AtAddresses* ip_sink;
/* The mode changes on a reply or a timeout, not when a command starts:
 * marking it unknown for every command made the MAIN SCREEN indicator
 * flicker during its live checks. */
static u8 run_raw(const char* cmd,u8 cmd_in_flash,u16 frames,EspAtResult* r){
	if(esp_apply_progress) esp_apply_progress(EspWifiStepName());
	char line[96];
	u8 len=0;
	memset(r,0,sizeof(EspAtResult));
	EspUartFlushRx();
	if(cmd_in_flash) EspUartWrite_P((PGM_P)cmd);
	else EspUartWrite(cmd);
	EspUartWrite_P(PSTR("\r\n"));
	while(frames--){
        if(esp_apply_progress) esp_apply_progress(EspWifiStepName());
		while(1){
			s16 rr=EspUartGet();
			if(rr<0) break;
			u8 c=(u8)rr;
			r->rx_bytes++;
			if(c=='\r') continue;
			if(c=='\n'){
				line[len]=0;
				if(!strcmp_P(line,PSTR("OK"))){
					ESP_MODE(ESP_MODE_AT);
					r->ok=1;
                    DIAG_AT_RESULT(cmd,cmd_in_flash,0,r->rx_bytes);
					return 1;
				}
				if(!strcmp_P(line,PSTR("ERROR")) || strstr_P(line,PSTR("FAIL"))){
                    if(!strcmp_P(line,PSTR("ERROR")))ESP_MODE(ESP_MODE_AT);
					r->error=1;
                    DIAG_AT_RESULT(cmd,cmd_in_flash,1,r->rx_bytes);
					return 0;
				}
				if(!strcmp_P(line,PSTR(ESP_FW_IDENTITY))) r->firmware_current=1;
                if(capture_version && !strncmp_P(line,PSTR("AT version:"),11)){
                    strncpy(esp_at_version,line+11,sizeof(esp_at_version)-1);
                    esp_at_version[sizeof(esp_at_version)-1]=0;
                }
                if(!strncmp_P(line,PSTR("+CWMODE_DEF:"),12)&&line[12]>='1'&&line[12]<='3'&&!line[13])r->legacy_wifi=1;
                if(!strncmp_P(line,PSTR("+CIPDOMAIN:\""),12)&&EspIp4(line+12))r->dns_valid=1;
                if(!strcmp_P(line,PSTR("CONNECT")))r->tcp_connected|=1;
                if(!strncmp_P(line,PSTR("+CIPSTATUS:0,\"TCP\","),19))r->tcp_connected|=2;
                parse_mac(line);
                parse_ssid(line);
                parse_time(line,r->ntp_time);
#ifndef ESP_AT_ENROLL
                parse_ping(line,r);
                /* +UNLINK:<deferral>,<state> from deferred-link firmware. */
                if(!strncmp_P(line,PSTR("+UNLINK:"),8)){esp_unlink[0]=line[8];esp_unlink[1]=line[10];}
                if(!strncmp_P(line,PSTR("+UNPRESENCE:"),12)&&(line[12]=='0'||line[12]=='1'))
                    esp_bl6_presence=(u8)(line[12]-'0');
                if(!strncmp_P(line,PSTR("+UNRETURN:\""),11))
                    esp_bl6_shell=(!strncmp_P(line+11,PSTR("UNOS.UZE\",1"),11))?1:0;
#endif
                if(!strncmp_P(line,PSTR("+CWJAP:"),7) && line[7]>='1' && line[7]<='9' && !line[8]) r->join_error=line[7]-'0';
                const char* ip=0;u8 family=0;
                if(!strncmp_P(line,PSTR("+CIFSR:STAIP,\""),14)&&EspIp4(line+14)){ip=line+14;family=1;}
                if(!strncmp_P(line,PSTR("+CIFSR:STAIP6GL,\""),17)&&EspIp6(line+17)){ip=line+17;family=2;}
                if(ip){
                    u8 n=strlen(ip)-1;
                    if(ip_sink){
                        if(family==1){memcpy(ip_sink->ip,ip,n);ip_sink->ip[n]=0;}
                        else {memcpy(ip_sink->ip6,ip,n);ip_sink->ip6[n]=0;}
                    }
                    r->wifi_has_ip|=family;
                }
                if(!strncmp_P(line,PSTR("+CIPSTATUS:0,\"SSL\","),19))r->ssl_link=1;
                if(!strncmp_P(line,PSTR("+CIPSTATUS:0,\"SSLv6\","),21))r->ssl_link=2;
                if(!strncmp_P(line,PSTR("+CIPMODE:"),9))r->trans_mode=line[9];
				len=0;
				continue;
			}
			if(c>=32 && c<127 && len<sizeof(line)-1)
				line[len++]=(char)c;
		}
		if(EspAtForegroundIdle)EspAtForegroundIdle();
		WaitVsync(1);
	}
	r->timeout=1;
    ESP_MODE(ESP_MODE_UNKNOWN);
    DIAG_AT_RESULT(cmd,cmd_in_flash,2,r->rx_bytes);
	return 0;
}

u8 EspAtRunRaw(const char* cmd,u16 frames,EspAtResult* r){
	return run_raw(cmd,0,frames,r);
}

u8 EspAtRun(const char* cmd,u16 frames,EspAtResult* r){
	for(u8 retry=0;retry<2;retry++){
		if(EspAtRunRaw(cmd,frames,r))
			return 1;
		WaitVsync(20);
	}
	return 0;
}

u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult* r){
	for(u8 retry=0;retry<2;retry++){
		if(run_raw((const char*)cmd,1,frames,r))
			return 1;
		WaitVsync(20);
	}
	return 0;
}

u8 EspAtEnsureCommandMode(void){
    /* A saved tunnel may already be live. Escape before sending any AT bytes
     * so the Room server never receives them as malformed game commands. */
    return EspAtExitPassthrough();
}

static void foreground_wait(u8 frames){
    while(frames--){if(EspAtForegroundIdle)EspAtForegroundIdle();WaitVsync(1);}
}
u8 EspAtExitPassthrough(void){
    ESP_MODE(ESP_MODE_UNKNOWN);
    EspAtResult r;
	/* ESP-AT v2.3 SAVETRANSLINK may boot directly into passthrough. The escape
	 * sequence requires guard time and no CR/LF. Two video frames exceed 20 ms;
	 * after the trailing guard wait one second before issuing an AT command. */
	EspUartFlushRx();
	foreground_wait(2);
	EspUartPut('+'); EspUartPut('+'); EspUartPut('+');
	(void)EspUartDrain(30);
	foreground_wait(2);
	foreground_wait(60);
	EspUartFlushRx();
	return EspAtRun_P(PSTR("AT"),120,&r);
}

u8 EspAtFirmwareCurrent(void){
    EspAtResult r;
    u8 current=EspAtRun_P(PSTR("AT+UZFW?"),120,&r) && r.firmware_current;
    esp_time_enabled=current; esp_time_utc[0]=0;
    return current;
}

u8 __attribute__((noinline)) EspAtReadVersion(void){
    EspAtResult r;esp_at_version[0]=0;capture_version=1;
    u8 ok=EspAtRun_P(PSTR("AT+GMR"),120,&r);
    capture_version=0;
    if(!ok)esp_at_version[0]=0;
    return ok&&esp_at_version[0];
}

void EspTimeIdle(void){
    static u16 delay;
    EspAtResult r;
    if(!esp_time_enabled){delay=0;esp_time_utc[0]=0;return;}
    if(EspModeGet && EspModeGet()!=ESP_MODE_AT){delay=0;return;}
    if(delay){delay--;return;}
    delay=600; /* Retry/poll every ten idle seconds, bounded UART wait. */
    if(esp_time_enabled==1){
        if(run_raw(PSTR("AT+CIPSNTPCFG=1,0,\"pool.ntp.org\",\"time.google.com\""),1,30,&r))
            esp_time_enabled=2;
    }else{
        esp_time_utc[0]=0;
        if(run_raw(PSTR("AT+CIPSNTPTIME?"),1,30,&r)) memcpy(esp_time_utc,r.ntp_time,6);
    }
}

u8 __attribute__((noinline,section(".text"))) EspAtWifiConnected(void){
    EspAtResult r;AtAddresses addresses;
    addresses.ip[0]=addresses.ip6[0]=0;
    esp_wifi_mac[0]=0;capture_wifi=1;ip_sink=&addresses;
    u8 ok=run_raw(PSTR("AT+CIFSR"),1,60,&r);
    capture_wifi=0;ip_sink=0;if(!ok)esp_wifi_mac[0]=0;
    u8 ready=ok&&r.wifi_has_ip;
    esp_wifi_families=ready?r.wifi_has_ip:0;
    if(ready){if(DiagWifiSnapshot)DiagWifiSnapshot(addresses.ip);strcpy(esp_wifi_ip,addresses.ip);strcpy(esp_wifi_ip6,addresses.ip6);}
    else esp_wifi_ip[0]=esp_wifi_ip6[0]=0;
    return ready;
}

u8 EspAtWifiSsid(char ssid[33],u8* state){
    EspAtResult r;ssid[0]=0;*state=255;ssid_valid=0;capture_ssid=ssid;
    u8 ok=run_raw(PSTR("AT+CWSTATE?"),1,60,&r);
    if(!ok && r.error){ssid_valid=0;ok=run_raw(PSTR("AT+CWJAP_DEF?"),1,60,&r);}
    capture_ssid=0;
    if(!ok || !ssid_valid){ssid[0]=0;return 0;}
    *state=ssid_state;return 1;
}

u8 EspReconnectSavedWifi(void){
    EspAtResult r;esp_wifi_step=8;esp_wifi_error=esp_wifi_join_error=0;esp_wifi_rx=0;
    u8 ok=run_raw(PSTR("AT+CWJAP"),1,1800,&r);
    esp_wifi_error=r.error?1:r.timeout?2:0;esp_wifi_join_error=r.join_error;esp_wifi_rx=r.rx_bytes;
    return ok;
}

u8 EspAtPing(const char* host,u16* milliseconds){
    EspAtResult r; char cmd[UZENET_HOST_BYTES+12];
    if(!milliseconds || !UzenetConfigHostValid(host)) return 0;
    sprintf_P(cmd,PSTR("AT+PING=\"%s\""),host);
    if(!EspAtRunRaw(cmd,600,&r) || !r.ping_valid) return 0;
    *milliseconds=r.ping_ms; return 1;
}

static const u32 kProbeBauds[] PROGMEM={
	9600UL,115200UL,19200UL,38400UL,57600UL,
	74880UL,223460UL
};

static u8 g_probe_cancelled;
static u8 g_probe_saw_data;

static u8 probe_once(u32 baud,u8 attempt,u8 attempts,
		EspProbeStatusFn status){
	char line[32];
	u8 len=0;
	u16 rx_bytes=0;
	u8 changed=0;
	EspUartFlushRx();
	EspUartWrite_P(PSTR("AT\r\n"));
	for(u8 frame=0;frame<180;frame++){
		while(1){
			s16 rr=EspUartGet();
			if(rr<0) break;
			u8 c=(u8)rr;
			rx_bytes++;
			g_probe_saw_data=1;
			if(c=='\r') continue;
			if(c=='\n'){
				line[len]=0;
				if(status && !status(baud,attempt,attempts,line,rx_bytes)){
					g_probe_cancelled=1;
					return 0;
				}
				if(!strcmp_P(line,PSTR("OK"))){ESP_MODE(ESP_MODE_AT);return 1;}
				len=0;
				changed=0;
				continue;
			}
			if(len<sizeof(line)-1){
				line[len++]=(c>=32 && c<127)?(char)c:'.';
				changed=1;
			}
		}
		line[len]=0;
		if(changed && status){
			if(!status(baud,attempt,attempts,line,rx_bytes)){
				g_probe_cancelled=1;
				return 0;
			}
			changed=0;
		}
		if(InputPad()&BTN_B){
			g_probe_cancelled=1;
			return 0;
		}
		WaitVsync(1);
	}
	if(status){
		line[len]=0;
		if(!status(baud,attempt,attempts,line,rx_bytes)){
			g_probe_cancelled=1;
			return 0;
		}
	}
	return 0;
}

static u8 probe_all(u32* found,EspProbeStatusFn status,u8 escape){
	const u8 attempts=3;
	g_probe_cancelled=0;
	g_probe_saw_data=0;
	for(u8 i=0;i<sizeof(kProbeBauds)/sizeof(kProbeBauds[0]);i++){
		u32 baud=pgm_read_dword(&kProbeBauds[i]);
		EspUartReopen(baud);
		WaitVsync(2);
        if(escape){
            if(status && !status(baud,0,attempts,0,0)){
                g_probe_cancelled=1; return 0;
            }
            /* Escape a saved tunnel BEFORE probing AT at this baud. No
             * reset, persistent baud change or Wi-Fi change is performed. */
            WaitVsync(2);
            EspUartWrite_P(PSTR("+++"));
            if(!EspUartDrain(30)) continue;
            WaitVsync(62);
        }
		for(u8 tries=0;tries<attempts;tries++){
			if(status && !status(baud,(u8)(tries+1),attempts,0,0)){
				g_probe_cancelled=1;
				return 0;
			}
			if(probe_once(baud,(u8)(tries+1),attempts,status)){
				*found=baud;
				return 1;
			}
			if(g_probe_cancelled) return 0;
			WaitVsync(4);
		}
	}
	return 0;
}

u8 EspProbeAtBaudEx(u32* found,EspProbeStatusFn status){
    return probe_all(found,status,0);
}
u8 EspProbeAtBaudEscaped(u32* found,EspProbeStatusFn status){
    return probe_all(found,status,1);
}

u8 EspProbeAtBaud(u32* found){
	return EspProbeAtBaudEx(found,0);
}

u8 EspProbeWasCancelled(void){
	return g_probe_cancelled;
}

u8 EspProbeSawData(void){
	return g_probe_saw_data;
}

static u8 bssid_valid(const char* s){
	if(!s[0]) return 1;
	for(u8 i=0;i<17;i++){
		char c=s[i];
		if((i%3)==2){
			if(c!=':') return 0;
		}else if(!((c>='0' && c<='9') ||
				(c>='a' && c<='f') ||
				(c>='A' && c<='F'))){
			return 0;
		}
	}
	return s[17]==0;
}

static u8 validate_wifi_cfg(void){
	u8 ssid_len=0;
	u8 pass_len=0;
	while(g_cfg.ssid[ssid_len]) ssid_len++;
	while(g_cfg.pass[pass_len]) pass_len++;
	if(ssid_len<1 || ssid_len>32) return 0;
	if(!bssid_valid(g_cfg.bssid)) return 0;
	if(g_cfg.open_network) return 1;
	if(pass_len<8 || pass_len>63) return 0;
	return 1;
}

static u8 build_join_cmd(char* cmd,u16 cmd_size,u8 legacy){
	u16 used;
	strcpy_P(cmd,legacy?PSTR("AT+CWJAP_DEF=\""):PSTR("AT+CWJAP=\""));
	used=strlen(cmd);
	if(used>=cmd_size || !EspAtEscape(cmd+used,(u8)(cmd_size-used),g_cfg.ssid))
		return 0;
	used=strlen(cmd);
	if((u16)(used+4u)>=cmd_size) return 0;
	strcpy_P(cmd+used,PSTR("\",\""));
	used+=3;
	if(!g_cfg.open_network){
		if(!EspAtEscape(cmd+used,(u8)(cmd_size-used),g_cfg.pass))
			return 0;
		used=strlen(cmd);
	}
	if((u16)(used+2u)>cmd_size) return 0;
	cmd[used++]='"';
	if(g_cfg.bssid[0]){
		if((u16)(used+21u)>cmd_size) return 0;
		cmd[used++]=',';
		cmd[used++]='"';
		strcpy(cmd+used,g_cfg.bssid);
		used+=17;
		cmd[used++]='"';
	}
	cmd[used]=0;
	return 1;
}

u8 esp_wifi_step,esp_wifi_error,esp_wifi_join_error;
u16 esp_wifi_rx;
PGM_P EspWifiStepName(void){
    static const char names[] PROGMEM="done\0settings\0baud probe\0AT\0SYSSTORE\0CWMODE\0CWAUTOCONN\0CWDHCP\0CWJAP join\0UART_CUR\0UART_DEF\0AT at 9600\0CIPMUX\0CIPMODE\0TCP listener\0UART_DEF\0AT check\0WiFi workspace";
    return FlashText(names,esp_wifi_step,17);
}

u8 EspConnectWifi(void){
	/* The screen already holds a progress lease. Keep the maximum escaped
     * SSID/password command out of the AVR stack and below the reply parser. */
    char* cmd=(char*)UiProgressWorkspace();
#define WIFI_COMMAND_BYTES 224u
	EspAtResult r={0};
    u8 legacy=0;
    esp_wifi_step=1; esp_wifi_error=esp_wifi_join_error=0; esp_wifi_rx=0;
    if(!cmd){esp_wifi_step=17;goto failed;}
	if(!validate_wifi_cfg()) goto failed;
	esp_wifi_step=2;
    if(!EspProbeAtBaud(&g_cfg.at_baud)) goto failed;
	esp_wifi_step=3;
    if(!EspAtRun_P(PSTR("AT"),60,&r)) goto failed;
	/* ESP-AT v2.3 uses AT+SYSSTORE instead of the old Wi-Fi _DEF forms. */
	esp_wifi_step=4;
    if(!EspAtRun_P(PSTR("AT+SYSSTORE=1"),60,&r)){
        /* An ERROR can mean legacy non-OS AT. A timeout is never permission
         * to assume support or issue more settings commands. */
        if(!r.error)goto failed;
        u16 previous_rx=r.rx_bytes;
        if(!EspAtRun_P(PSTR("AT+CWMODE_DEF?"),60,&r)||!r.legacy_wifi){
            r.error=1;r.timeout=0;r.rx_bytes=previous_rx;goto failed;
        }
        legacy=1;
    }
	esp_wifi_step=5;
    sprintf_P(cmd,legacy?PSTR("AT+CWMODE_DEF=%u"):PSTR("AT+CWMODE=%u"),(unsigned)g_cfg.wifi_mode);
	if(!EspAtRun(cmd,120,&r)) goto failed;
	esp_wifi_step=6;
    sprintf_P(cmd,PSTR("AT+CWAUTOCONN=%u"),(unsigned)g_cfg.autoconn);
	if(!EspAtRun(cmd,60,&r)) goto failed;
	esp_wifi_step=7;
    if(legacy)sprintf_P(cmd,PSTR("AT+CWDHCP_DEF=1,%u"),(unsigned)g_cfg.dhcp_sta);
    else sprintf_P(cmd,PSTR("AT+CWDHCP=%u,1"),(unsigned)g_cfg.dhcp_sta);
	if(!EspAtRun(cmd,90,&r)) goto failed;
	esp_wifi_step=8;
    /* IPv6 support is optional for WiFi; legacy modules remain IPv4-only. */
    if(!legacy&&!EspAtRun_P(PSTR("AT+CIPV6=1"),90,&r)&&!r.error)goto failed;
    if(!build_join_cmd(cmd,WIFI_COMMAND_BYTES,legacy)) goto failed;
	if(!EspAtRun(cmd,1200,&r)) goto failed;
    esp_wifi_step=9;
    if(g_cfg.at_baud!=9600UL){
        EspUartWrite_P(PSTR("AT+UART_CUR=9600,8,1,0,0\r\n"));
        if(!EspUartDrain(120)) goto failed;
        WaitVsync(3); EspUartReopen(9600UL); g_cfg.at_baud=9600UL; WaitVsync(2);
        if(!EspAtRun_P(PSTR("AT"),60,&r)) goto failed;
    }
    esp_wifi_step=10;
    if(!EspAtRun_P(PSTR("AT+UART_DEF=9600,8,1,0,0"),120,&r)) goto failed;
    g_cfg.at_baud=9600UL;
    esp_wifi_step=11;
    if(!EspAtRun_P(PSTR("AT"),60,&r)) goto failed;
    g_cfg_dirty&=~1;
    esp_wifi_step=0; return 1;
failed:
    esp_wifi_error=r.error?1:(r.timeout?2:0);
    esp_wifi_join_error=r.join_error; esp_wifi_rx=r.rx_bytes;
    return 0;
}

u8 EspApplyDefaults(void){
    char cmd[64];
    EspAtResult r;
    if(!EspConnectWifi()) return 0;
	esp_wifi_step=12;
	sprintf_P(cmd,PSTR("AT+CIPMUX=%u"),(unsigned)g_cfg.cipmux);
	if(!EspAtRun(cmd,60,&r)) return 0;
	esp_wifi_step=13;
	sprintf_P(cmd,PSTR("AT+CIPMODE=%u"),(unsigned)g_cfg.transparent);
	if(!EspAtRun(cmd,60,&r)) return 0;
	esp_wifi_step=14;
	if(g_cfg.server_enable){
		sprintf_P(cmd,PSTR("AT+CIPSERVER=1,%u"),(unsigned)g_cfg.server_port);
		if(!EspAtRun(cmd,90,&r)) return 0;
	}else{
		if(!EspAtRun_P(PSTR("AT+CIPSERVER=0"),90,&r)) return 0;
	}
	esp_wifi_step=15;
	sprintf_P(cmd,PSTR("AT+UART_DEF=%lu,8,1,0,0"),(unsigned long)g_cfg.at_baud);
	if(!EspAtRun(cmd,120,&r)) return 0;
	EspUartReopen(g_cfg.at_baud);
	esp_wifi_step=16;
	if(!EspAtRun_P(PSTR("AT"),60,&r)) return 0;
    g_cfg_dirty&=~2;
    return 1;
}

#ifndef ESP_AT_ENROLL
u8 __attribute__((noinline)) EspAtReadBl6Prefs(void){
    EspAtResult r;
    esp_bl6_presence=2; esp_bl6_shell=2;
    u8 ok=EspAtRun_P(PSTR("AT+UNPRESENCE?"),90,&r);
    if(ok && esp_bl6_presence>1) ok=0;
    (void)EspAtRun_P(PSTR("AT+UNRETURN?"),90,&r);
    return ok;
}
u8 __attribute__((noinline)) EspAtSetPresence(u8 show){
    EspAtResult r;
    if(!EspAtRun_P(show?PSTR("AT+UNPRESENCE=1"):PSTR("AT+UNPRESENCE=0"),120,&r)) return 0;
    esp_bl6_presence=show?1:0;
    return 1;
}
u8 __attribute__((noinline)) EspAtSetBootShell(u8 unos){
    EspAtResult r;
    if(!EspAtRun_P(unos?PSTR("AT+UNRETURN=\"UNOS.UZE\",1"):PSTR("AT+UNRETURN=\"\""),120,&r)) return 0;
    esp_bl6_shell=unos?1:0;
    return 1;
}
#endif
