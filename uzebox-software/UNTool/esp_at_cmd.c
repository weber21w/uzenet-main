#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "esp_cfg.h"
#include "esp_at_escape.h"
#include <string.h>
#include <stdio.h>

static void add_first_line(EspAtResult* r,const char* line){
	if(r->first_line[0]) return;
	if(!line[0]) return;
	strncpy(r->first_line,line,sizeof(r->first_line)-1);
	r->first_line[sizeof(r->first_line)-1]=0;
}

static u8 run_raw(const char* cmd,u8 cmd_in_flash,u16 frames,EspAtResult* r){
	char line[48];
	u8 len=0;
	memset(r,0,sizeof(EspAtResult));
	EspUartFlushRx();
	if(cmd_in_flash) EspUartWrite_P((PGM_P)cmd);
	else EspUartWrite(cmd);
	EspUartWrite_P(PSTR("\r\n"));
	while(frames--){
		while(1){
			s16 rr=EspUartGet();
			if(rr<0) break;
			u8 c=(u8)rr;
			r->rx_bytes++;
			if(c=='\r') continue;
			if(c=='\n'){
				line[len]=0;
				if(!strcmp_P(line,PSTR("OK"))){
					r->ok=1;
					return 1;
				}
				if(!strcmp_P(line,PSTR("ERROR")) || strstr_P(line,PSTR("FAIL"))){
					r->error=1;
					add_first_line(r,line);
					return 0;
				}
				add_first_line(r,line);
				len=0;
				continue;
			}
			if(c>=32 && c<127 && len<sizeof(line)-1)
				line[len++]=(char)c;
		}
		WaitVsync(1);
	}
	r->timeout=1;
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
	EspAtResult r;
	if(EspAtRun_P(PSTR("AT"),60,&r)) return 1u;
	/* ESP-AT v2.3 SAVETRANSLINK may boot directly into passthrough. The escape
	 * sequence requires guard time and no CR/LF. Two video frames exceed 20 ms;
	 * after the trailing guard wait one second before issuing an AT command. */
	EspUartFlushRx();
	WaitVsync(2);
	EspUartPut('+'); EspUartPut('+'); EspUartPut('+');
	(void)EspUartDrain(30);
	WaitVsync(2);
	WaitVsync(60);
	EspUartFlushRx();
	return EspAtRun_P(PSTR("AT"),120,&r);
}

static const u32 kProbeBauds[] PROGMEM={
	115200UL,9600UL,19200UL,38400UL,57600UL,
	74880UL,230400UL,460800UL,921600UL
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
	for(u8 frame=0;frame<24;frame++){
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
				if(!strcmp_P(line,PSTR("OK"))) return 1;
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
		if(ReadJoypad(0)&BTN_B){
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

u8 EspProbeAtBaudEx(u32* found,EspProbeStatusFn status){
	const u8 attempts=2;
	g_probe_cancelled=0;
	g_probe_saw_data=0;
	for(u8 i=0;i<sizeof(kProbeBauds)/sizeof(kProbeBauds[0]);i++){
		u32 baud=pgm_read_dword(&kProbeBauds[i]);
		EspUartReopen(baud);
		WaitVsync(2);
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

static u8 build_join_cmd(char* cmd,u16 cmd_size){
	u16 used;
	strcpy_P(cmd,PSTR("AT+CWJAP=\""));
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

u8 EspApplyDefaults(void){
	char cmd[224];
	EspAtResult r;
	if(!validate_wifi_cfg()) return 0;
	if(!EspProbeAtBaud(&g_cfg.at_baud)) return 0;
	if(!EspAtRun_P(PSTR("AT"),60,&r)) return 0;
	/* ESP-AT v2.3 uses AT+SYSSTORE instead of the old Wi-Fi _DEF forms. */
	if(!EspAtRun_P(PSTR("AT+SYSSTORE=1"),60,&r)) return 0;
	sprintf_P(cmd,PSTR("AT+CWMODE=%u"),(unsigned)g_cfg.wifi_mode);
	if(!EspAtRun(cmd,120,&r)) return 0;
	sprintf_P(cmd,PSTR("AT+CWAUTOCONN=%u"),(unsigned)g_cfg.autoconn);
	if(!EspAtRun(cmd,60,&r)) return 0;
	sprintf_P(cmd,PSTR("AT+CWDHCP=1,%u"),(unsigned)g_cfg.dhcp_sta);
	if(!EspAtRun(cmd,90,&r)) return 0;
	if(!build_join_cmd(cmd,sizeof(cmd))) return 0;
	if(!EspAtRun(cmd,1200,&r)) return 0;
	sprintf_P(cmd,PSTR("AT+CIPMUX=%u"),(unsigned)g_cfg.cipmux);
	if(!EspAtRun(cmd,60,&r)) return 0;
	sprintf_P(cmd,PSTR("AT+CIPMODE=%u"),(unsigned)g_cfg.transparent);
	if(!EspAtRun(cmd,60,&r)) return 0;
	if(g_cfg.server_enable){
		sprintf_P(cmd,PSTR("AT+CIPSERVER=1,%u"),(unsigned)g_cfg.server_port);
		if(!EspAtRun(cmd,90,&r)) return 0;
	}else{
		if(!EspAtRun_P(PSTR("AT+CIPSERVER=0"),90,&r)) return 0;
	}
	sprintf_P(cmd,PSTR("AT+UART_DEF=%lu,8,1,0,0"),(unsigned long)g_cfg.at_baud);
	if(!EspAtRun(cmd,120,&r)) return 0;
	EspUartReopen(g_cfg.at_baud);
	return EspAtRun_P(PSTR("AT"),60,&r);
}
