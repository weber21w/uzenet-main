#include "flash_text.h"
#include "uzenet_assoc.h"
#include "platform_uart.h"
#include "esp_at_cmd.h"
#include "esp_coproc_ctl.h"
#include "esp_mode.h"
#include <stdio.h>
#include <string.h>
#include <avr/pgmspace.h>

u8 uzenet_ssl_failure;
void (*uzenet_ssl_progress)(u8 stage,u8 attempt);
static u8 assoc_diag_code;
PGM_P UzenetAssocDiagText_P(void){
	if(!assoc_diag_code) return 0;
	static const char texts[] PROGMEM=
		"ESP unresponsive after reboot\0"
		"ESP crash/WDT during TLS (power?)\0"
		"TLS cert/key handshake rejected\0"
		"DNS failed for UzeNet server\0"
		"TCP :34567 blocked or timed out\0"
		"No Wi-Fi IP after ESP reboot\0"
		"NTP clock unsynced (UDP 123?)";
	return FlashText(texts,(unsigned int)(assoc_diag_code-1u),6);
}
static void ssl_stage(u8 stage,u8 attempt){if(uzenet_ssl_progress)uzenet_ssl_progress(stage,attempt);}

#define UZENET_PORT 34567u
#define CERT_ONLY_LEN 14u
#define UZENET_LINK_PING 0x37u
#define UZENET_LINK_PONG 0x38u
#define UZENET_TOOL_VER  0x3Au
#define UZENET_RSVP 0x36u

static const u8 kProbe[CERT_ONLY_LEN] PROGMEM={
	0x20,'U','N','T','O','O','L','0','0',
	0x26,0x00,0x00,
	0x35,0x00
};

/* IPv4 or IPv6 for the saved link, from the current SSL socket or else the
 * station's addresses. Its own frame, before config_saved_link's buffers. */
static void __attribute__((noinline)) detect_tls_family(void){
    EspAtResult r;
    if(EspAtRun_P(PSTR("AT+CIPSTATUS"),120,&r)&&r.ssl_link)esp_tls_family=r.ssl_link;
    else if(EspAtWifiConnected())esp_tls_family=(esp_wifi_families&1)?1:2;
}
/* The caller has just ensured AT command mode and detected the TLS family.
 * Save UzeNet's link privately via binary COPROC_SYS_LINK_SAVE without
 * modifying stock AT+SAVETRANSLINK or persisting CIPMODE=1 / CIPSSLCCONF. */
static u8 __attribute__((noinline)) config_saved_link(const char* host){
	EspAtResult r; char cmd[72];
	(void)EspAtRun_P(PSTR("AT+CIPCLOSE"),90,&r);
	if(!EspAtRun_P(PSTR("AT+SYSSTORE=0"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPMUX=0"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPMODE=1"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPSSLCCONF=3,0,1"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPRECONNINTV=10"),120,&r) ||
	   !EspAtRun_P(PSTR("AT+CIPSNTPCFG=1,0"),120,&r)) return 0u;
	sprintf_P(cmd,PSTR("AT+CIPSSLCCN=\"%s\""),host);
	if(!EspAtRun(cmd,120,&r)) return 0u;
	sprintf_P(cmd,PSTR("AT+CIPSSLCSNI=\"%s\""),host);
	if(!EspAtRun(cmd,120,&r)) return 0u;
	if(!EspAtRun_P(PSTR("AT+UART_DEF=9600,8,1,0,0"),180,&r)) return 0u;
	if(esp_tls_family==2&&!EspAtRun_P(PSTR("AT+CIPV6=1"),90,&r))return 0;
	return EspCoprocLinkSave(host,UZENET_PORT,esp_tls_family==2?1u:0u);
}

static void link_wait(u16 frames){
    while(frames--){
        if(esp_apply_progress) esp_apply_progress(PSTR("Verify saved TLS link"));
        if(EspAtForegroundIdle)EspAtForegroundIdle();
        WaitVsync(1);
    }
}

static u8 wait_raw_byte(u8 wanted,u16 frames){
	while(frames--){
		while(1){ s16 rr=EspUartGet(); if(rr<0) break; if((u8)rr==wanted){ESP_MODE(ESP_MODE_TUNNEL);return 1u;} }
		link_wait(1);
	}
	return 0u;
}

u8 UzenetPollSavedLink(void){
    if(!EspModeGet || EspModeGet()!=ESP_MODE_TUNNEL)return 0;
    EspUartFlushRx();EspUartPut(UZENET_LINK_PING);
    if(!EspUartDrain(30)){uzenet_ssl_failure=UZSSL_TX_FAILED;return 0;}
    if(!wait_raw_byte(UZENET_LINK_PONG,60)){uzenet_ssl_failure=UZSSL_NO_REPLY;return 0;}
    uzenet_ssl_failure=UZSSL_OK;return 1;
}

static u8 __attribute__((noinline,section(".text"))) send_tool_ver_req(void){
    if(EspModeGet()!=ESP_MODE_TUNNEL)return 0;
    EspUartFlushRx();
    EspUartPut(UZENET_TOOL_VER);
#ifdef UNTOOL_ESP32C3
    EspUartPut(1);
#else
    EspUartPut(0);
#endif
    return EspUartDrain(30);
}

u32 __attribute__((noinline,section(".text.after_m80"))) UzenetCheckToolBuild(void){
    if(!send_tool_ver_req())return 0;
    u32 b;u8 st=0;
    for(u8 f=60;f--;WaitVsync(1)){
        s16 c;
        while((c=EspUartGet())>=0){
            u8 v=(u8)c;
            if(st<2){st=(v==(u8)('U'+st))?(u8)(st+1):0;}
            else{b=(b>>8)|((u32)v<<24);if(++st==6)return b;}
        }
    }
    return 0;
}

u8 UzenetCheckSavedLink(void){
    EspAtResult r;
    /* AT+CIPSEND without a length resumes an already connected passthrough
     * link. No socket, login, saved configuration or game selection is changed. */
    for(u8 attempt=0;attempt<3;attempt++){
        u8 ready=EspAtRunRaw("AT+CIPSEND",120,&r);
        if(!ready && !r.timeout){WaitVsync(60);continue;}
        u8 replied=0;
        if(ready && wait_raw_byte('>',60)){
            EspUartFlushRx(); EspUartPut(UZENET_LINK_PING);
            replied=EspUartDrain(60) && wait_raw_byte(UZENET_LINK_PONG,120);
        }
        /* Never send an AT probe as data through the live tunnel. */
        if(!EspAtExitPassthrough()) return 2;
        return replied;
    }
    return 0;
}

static u8 verify_raw_link(u8 boot_wait){
    /* A ping proves passthrough without choosing a ROM on the Room socket.
     * Allow up to ~38s after boot so slow mesh Wi-Fi, DHCP, SNTP, and
     * 80 MHz ESP8266 mbedTLS handshakes can finish cleanly. */
    for(u8 attempt=0;attempt<(boot_wait?15u:12u);attempt++){
        ssl_stage(UZSSL_WAIT,attempt+1);
        if(attempt)link_wait(60);
        else if(boot_wait)link_wait(120);
        EspUartFlushRx();
        EspUartPut(UZENET_LINK_PING);
        if(!EspUartDrain(60)){uzenet_ssl_failure=UZSSL_TX_FAILED;return 0;}
        if(wait_raw_byte(UZENET_LINK_PONG,90))return 1;
    }
    return 0;
}

/* AT results belong only to the operation using them. In particular, do
 * not hold one across the escape parser or its foreground UI callbacks. */
static u8 __attribute__((noinline)) resume_ssl_transport(void){
    EspAtResult r;
    ssl_stage(UZSSL_RESUME,0);
    if(!EspAtRunRaw("AT+CIPSEND",120,&r))uzenet_ssl_failure=UZSSL_SEND_FAILED;
    else if(!wait_raw_byte('>',60))uzenet_ssl_failure=UZSSL_NO_PROMPT;
    else {
        ssl_stage(UZSSL_REPLY,0);
        EspUartFlushRx();EspUartPut(UZENET_LINK_PING);
        if(!EspUartDrain(60))uzenet_ssl_failure=UZSSL_TX_FAILED;
        else if(!wait_raw_byte(UZENET_LINK_PONG,120))uzenet_ssl_failure=UZSSL_NO_REPLY;
        else {ssl_stage(UZSSL_ACTIVE,0);return 1;}
    }
    return 0;
}
static u8 __attribute__((noinline)) resume_ssl(void){
    if(resume_ssl_transport())return 1;
    if(!EspAtExitPassthrough()){uzenet_ssl_failure=UZSSL_AT_UNAVAILABLE;return 2;}
    return 0;
}
/* Deferred-link firmware boots holding the saved link, in AT mode.
 * Binary COPROC_SYS_LINK_START starts it and emits "\r\n>" for passthrough. */
static u8 __attribute__((noinline)) start_held_link(void){
    return EspCoprocLinkStart() && wait_raw_byte('>',180);
}
/* After a reset: a saved link that starts at boot prints "\r\n>". If
 * none comes, the firmware is holding it: start it via binary SYS_CTL. */
static u8 boot_link(void){
    return wait_raw_byte('>',300) || start_held_link();
}
/* Start a held link and prove it with a ping. 1 on success. */
static u8 __attribute__((noinline)) resume_held_link(void){
    if(!start_held_link())return 0;
    if(verify_raw_link(1)){uzenet_ssl_failure=UZSSL_OK;ssl_stage(UZSSL_ACTIVE,0);return 1;}
    if(!EspAtExitPassthrough()){uzenet_ssl_failure=UZSSL_AT_UNAVAILABLE;return 2;}
    uzenet_ssl_failure=UZSSL_NO_REPLY;return 0;
}
/* 0=query failed, 1=no SSL socket, 2=SSL socket. */
static u8 __attribute__((noinline)) saved_ssl_socket(void){
    EspAtResult r;
    ssl_stage(UZSSL_STATUS,0);
    if(!EspAtRun_P(PSTR("AT+CIPSTATUS"),120,&r)){uzenet_ssl_failure=UZSSL_STATUS_FAILED;return 0;}
    return r.ssl_link?2:1;
}
/* Startup has already entered AT mode to identify the ESP. Reuse only
 * the SSL socket opened by its saved boot configuration. */
u8 __attribute__((noinline)) UzenetResumeBootSsl(void){
    u8 socket=saved_ssl_socket();
    if(!socket)return 0;
    if(socket!=2){
        uzenet_ssl_failure=UZSSL_NO_SOCKET;
        return resume_held_link();
    }
    uzenet_ssl_failure=UZSSL_OK;
    return resume_ssl();
}
u8 __attribute__((noinline)) UzenetCheckSslAutoconnect(void){
    /* Caller just completed a normal hardware reset at 9600 baud. Probe its
     * automatic connection directly: another reset discards its handshake.
     * Do not open a socket or enter passthrough before the raw challenge. */
    uzenet_ssl_failure=UZSSL_OK;
    u8 replied=verify_raw_link(0);
    ssl_stage(UZSSL_ESCAPE,0);
    if(!EspAtExitPassthrough()){uzenet_ssl_failure=UZSSL_AT_UNAVAILABLE;return 2;}
    u8 socket=saved_ssl_socket();
    if(!socket)return 0;
    if(!replied&&uzenet_ssl_failure==UZSSL_TX_FAILED)return 0;
    if(socket!=2){uzenet_ssl_failure=UZSSL_NO_SOCKET;return resume_held_link();}
    if(!replied){uzenet_ssl_failure=UZSSL_NO_AUTO_REPLY;return 0;}
    return resume_ssl();
}
PGM_P UzenetSslFailureText(void){return UzenetSslFailureTextFor(uzenet_ssl_failure);}
PGM_P UzenetSslFailureTextFor(u8 failure){
    switch(failure){
        case UZSSL_OK:return PSTR("Saved SSL verified");
        case UZSSL_NO_AUTO_REPLY:return PSTR("SSL socket present; no automatic raw reply");
        case UZSSL_AT_UNAVAILABLE:return PSTR("Could not restore AT command mode");
        case UZSSL_STATUS_FAILED:return PSTR("SSL status query failed");
        case UZSSL_NO_SOCKET:return PSTR("No saved SSL socket after reconnect wait");
        case UZSSL_SEND_FAILED:return PSTR("Could not resume SSL passthrough");
        case UZSSL_NO_PROMPT:return PSTR("Passthrough prompt missing");
        case UZSSL_TX_FAILED:return PSTR("UART transmit did not drain");
        default:return PSTR("SSL resumed; server did not reply");
    }
}

static u8 wait_room_proof(void){
    /* Mode-zero RSVP is ten bytes. Allow Internet/ESP buffering latency and
     * consume the whole reply, including fragmented packets and idle beacons.
     * A marker alone is not proof; never retry ROM_IDENTIFY on this socket. */
    u8 left=10;
    for(u16 frame=0;frame<300u;frame++){
        while(1){
            s16 rr=EspUartGet();
            if(rr<0) break;
            if(left==10 && (u8)rr!=UZENET_RSVP) continue;
            if(!--left) return 1;
        }
        link_wait(1);
    }
    return 0;
}

static UzenetAssocResult verify_raw_saved_link(void){
    if(!verify_raw_link(1)) return UZASSOC_LINK_PING_FAIL;
    for(u8 i=0;i<CERT_ONLY_LEN;i++) EspUartPut((u8)pgm_read_byte(&kProbe[i]));
    if(!EspUartDrain(60)) return UZASSOC_CERT_LOGIN_FAIL;
    return wait_room_proof()?UZASSOC_OK:UZASSOC_CERT_LOGIN_FAIL;
}

/* AT+RST with its own result, keeping 77 bytes off the caller's frame. */
static u8 __attribute__((noinline)) reboot_esp(void){
	EspAtResult r;
	return EspAtRun_P(PSTR("AT+RST"),180,&r);
}
/* Collect actionable diagnosis on Step 5/5 failure using stock AT +
 * binary SYS_CTL (crash record + SSL timing/error details). */
static void __attribute__((noinline)) diagnose_saved_link_failure(void){
	assoc_diag_code=0;
	if(!EspAtEnsureCommandMode()){ assoc_diag_code=1; return; }
	EspCoprocCrash cr;
	if(EspCoprocSysCtl(ESP_COPROC_SYS_CRASH_GET,0,0,0,&cr,sizeof(cr),0) &&
	   cr.valid && (cr.kind==1u || cr.kind==2u)){ assoc_diag_code=2; return; }
	EspCoprocSslInfo si;
	if(EspCoprocSysCtl(ESP_COPROC_SYS_SSL_INFO,0,0,0,&si,sizeof(si),0)){
		if(si.err_count && (si.last_tls_err || si.last_cert_flags)){ assoc_diag_code=3; return; }
		if(si.attempts && !si.dns_ms){ assoc_diag_code=4; return; }
		if(si.dns_ms && !si.tcp_ms){ assoc_diag_code=5; return; }
	}
	EspAtResult r;
	if(EspAtRun_P(PSTR("AT+CIPSTATUS"),90,&r) && !r.wifi_has_ip && !r.ssl_link){ assoc_diag_code=6; return; }
	if(EspAtRun_P(PSTR("AT+CIPSNTPTIME?"),90,&r) && !r.ntp_time[0]){ assoc_diag_code=7; return; }
}

UzenetAssocResult __attribute__((noinline)) UzenetConfigureAndVerifySavedLink(const char* host){
	assoc_diag_code=0;
	if(!host || !host[0]) return UZASSOC_SSL_CONFIG_FAIL;
	if(!EspAtEnsureCommandMode()) return UZASSOC_AT_FAIL;
	if(!esp_tls_family)detect_tls_family();
	if(!config_saved_link(host)) return UZASSOC_SAVE_LINK_FAIL;
	/* Saved UzeNet link takes effect after reboot. AT+RST normally returns OK
	 * before reset; after reset the persisted UART default is 9600. */
	if(!reboot_esp()) return UZASSOC_REBOOT_FAIL;
	EspUartReopen(9600UL);
    if(!boot_link()){ diagnose_saved_link_failure(); return UZASSOC_LINK_PING_FAIL; }
    UzenetAssocResult result=verify_raw_saved_link();
    if(result!=UZASSOC_OK){ diagnose_saved_link_failure(); return result; }
    /* The certificate proof selected UNTOOL00 on this Room socket. A title
     * needs a fresh login, not another ROM_IDENTIFY on that selected session.
     * Reboot from the saved settings, then prove only the raw link so the
     * next ROM owns the first identification. No enrollment is repeated. */
    if(!EspAtExitPassthrough()) return UZASSOC_AT_FAIL;
    if(!reboot_esp()) return UZASSOC_REBOOT_FAIL;
    EspUartReopen(9600UL);
    if(!boot_link() || !verify_raw_link(1)){ diagnose_saved_link_failure(); return UZASSOC_LINK_PING_FAIL; }
    return UZASSOC_OK;
}

PGM_P UzenetAssocResultText_P(UzenetAssocResult result){
	switch(result){
		case UZASSOC_OK:return PSTR("Saved mutual-TLS link verified");
		case UZASSOC_AT_FAIL:return PSTR("AT command mode unavailable");
		case UZASSOC_SSL_CONFIG_FAIL:return PSTR("Saved TLS setup failed");
		case UZASSOC_SAVE_LINK_FAIL:return PSTR("SAVETRANSLINK failed");
		case UZASSOC_REBOOT_FAIL:return PSTR("ESP reboot failed");
		case UZASSOC_LINK_PING_FAIL:return PSTR("Saved TLS link not ready");
		case UZASSOC_CERT_LOGIN_FAIL:return PSTR("Room proof reply incomplete");
		default:return PSTR("UzeNet saved link failed");
	}
}
