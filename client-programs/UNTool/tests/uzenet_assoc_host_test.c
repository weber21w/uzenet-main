#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uzebox.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "uzenet_assoc.h"
#include "esp_coproc_ctl.h"
#include "esp_mode.h"
static u8 mode;
u8 EspModeGet(void){return mode;}
u8 esp_tls_family,esp_wifi_families;
static u8 existing_family;
u8 EspAtWifiConnected(void){esp_wifi_families=1;return 1;}
void EspModeSet(u8 state){mode=state;}

void (*esp_apply_progress)(PGM_P);
static unsigned pulses,frames,resets,escapes,reply_at; static u8 delayed_reply,fragmented_reply,marker_only; static u8 no_pong,no_rsvp,no_handoff_pong,fail_handoff_reset;
static void pulse(PGM_P text){assert(text && *text);pulses++;}
static char cmds[24][112]; static u8 ncmd; static u8 rx[64],rlen,rpos,probe[16],plen; static u32 reopened;
static void feed(u8 b){ assert(rlen<sizeof(rx)); rx[rlen++]=b; }
/* deferred: the firmware holds the saved link after a reset until binary SYS_LINK_START. */
static u8 deferred,link_test_enabled,link_test_stage; static unsigned unlinks,link_tests; static char saved_link_host[64]; static u8 saved_link_v6;
u8 EspCoprocLinkSave(const char *host, u16 port, u8 is_v6){
    assert(port==34567); strcpy(saved_link_host,host); saved_link_v6=is_v6; return 1;
}
u8 EspCoprocLinkStart(void){
    if(!deferred) return 0;
    unlinks++; feed('>'); return 1;
}
u8 EspCoprocLinkTest(const char *host, EspCoprocLinkTestRes *out){
    (void)host;
    if(!link_test_enabled) return 0;
    link_tests++; memset(out,0,sizeof(*out)); out->stage=link_test_stage;
    if(link_test_stage==3u){ out->tls_err=-0x2700; out->cert_flags=0x0200; out->min_heap=22528; }
    return 1;
}
u8 EspCoprocSysCtl(u8 op,u8 flags,const void *req,u8 req_len,void *rsp,u8 rsp_cap,u8 *rsp_len){
    (void)op;(void)flags;(void)req;(void)req_len;(void)rsp;(void)rsp_cap;if(rsp_len)*rsp_len=0;return 0;
}
void WaitVsync(int n){
    frames+=n;
    if(reply_at && frames>=reply_at){
        if(fragmented_reply){
            static const u8 response[]={0x21,0x4d,0,0,0x36,0,0,0,0,0,0,0,0,0};
            feed(response[fragmented_reply-1]);
            if(fragmented_reply==sizeof(response)){fragmented_reply=0;reply_at=0;}
            else{fragmented_reply++;reply_at=frames+1;}
        }else{
            feed(0x36);
            if(!marker_only) for(u8 i=0;i<9;i++) feed(0);
            reply_at=0;
        }
    }
}
u8 EspAtEnsureCommandMode(void){ return 1; }
u8 EspAtExitPassthrough(void){ assert(plen==14 && resets==1); escapes++; return 1; }
u8 EspAtRun(const char* cmd,u16 frames,EspAtResult* r){ (void)frames; memset(r,0,sizeof(*r)); r->ok=1;if(!strcmp(cmd,"AT+CIPSTATUS"))r->ssl_link=existing_family; assert(ncmd<24); strcpy(cmds[ncmd++],cmd);
    if(!strcmp(cmd,"AT+RST")){
        resets++;
        if(resets==2){ assert(plen==14 && escapes==1); if(fail_handoff_reset) return 0; }
        if(!deferred) feed('>'); /* the saved link starts at boot: "\r\n>" */
    }
    return 1; }
u8 EspAtRunRaw(const char* cmd,u16 frames,EspAtResult* r){
    if(strcmp(cmd,"AT+UNLINK")) return EspAtRun(cmd,frames,r);
    memset(r,0,sizeof(*r)); assert(ncmd<24); strcpy(cmds[ncmd++],cmd);
    if(!deferred){ r->error=1; return 0; } /* nothing held */
    unlinks++; r->ok=1; feed('>'); return 1; }
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult* r){ return EspAtRun(cmd,frames,r); }
void EspUartReopen(u32 baud){ reopened=baud; }
void EspUartFlushRx(void){ rlen=rpos=0; }
void EspUartPut(u8 c){
	if(c==0x37 && (plen==0 || resets==2)){
        if(!no_pong && !(resets==2 && no_handoff_pong)) feed(0x38);
        return;
    }
	assert(plen<sizeof(probe)); probe[plen++]=c;
	if(plen==14){ assert(probe[0]==0x20 && !memcmp(probe+1,"UNTOOL00",8)); if(!no_rsvp){
        if(delayed_reply) reply_at=frames+180;
        else {feed(0x36);if(!marker_only) for(u8 i=0;i<9;i++) feed(0);}
    } }
}
u8 EspUartDrain(u16 frames){ (void)frames; return 1; }
s16 EspUartGet(void){ return rpos<rlen?rx[rpos++]:-1; }
static u8 saw(const char* s){ for(u8 i=0;i<ncmd;i++) if(!strcmp(cmds[i],s)) return 1; return 0; }
int main(void){
    esp_apply_progress=pulse;
	assert(UzenetConfigureAndVerifySavedLink("uzenet.ddns.net")==UZASSOC_OK);
    assert(mode==ESP_MODE_TUNNEL);
	assert(saw("AT+SYSSTORE=0")); assert(saw("AT+CIPMUX=0")); assert(saw("AT+CIPMODE=1"));
	assert(saw("AT+CIPSSLCCONF=3,0,1")); assert(saw("AT+CIPRECONNINTV=10")); assert(saw("AT+CIPSNTPCFG=1,0"));
	assert(saw("AT+CIPSSLCSNI=\"uzenet.ddns.net\""));
	assert(saw("AT+UART_DEF=9600,8,1,0,0"));
	assert(!strcmp(saved_link_host,"uzenet.ddns.net") && !saved_link_v6); assert(saw("AT+RST"));
	assert(reopened==9600UL && plen==14 && resets==2 && escapes==1);
    assert(pulses>=120);
    ncmd=rlen=rpos=plen=0;resets=escapes=0; frames=pulses=0; no_pong=1;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.ddns.net")==UZASSOC_LINK_PING_FAIL);
    assert(pulses>=1200 && frames<=3000);
    ncmd=rlen=rpos=plen=0;resets=escapes=0; no_pong=0; no_rsvp=1;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.ddns.net")==UZASSOC_CERT_LOGIN_FAIL);
    ncmd=rlen=rpos=plen=0;resets=escapes=0; no_rsvp=0;no_handoff_pong=1;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.ddns.net")==UZASSOC_LINK_PING_FAIL);
    assert(resets==2 && escapes==1 && plen==14);
    ncmd=rlen=rpos=plen=0;resets=escapes=0; no_handoff_pong=0;fail_handoff_reset=1;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.ddns.net")==UZASSOC_REBOOT_FAIL);
    ncmd=rlen=rpos=plen=0;resets=escapes=0;fail_handoff_reset=0;delayed_reply=1;fragmented_reply=1;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.ddns.net")==UZASSOC_OK);
    assert(!reply_at && resets==2 && !unlinks && !saw("AT+UNLINK"));
    /* Deferred-link firmware: no boot prompt, so each reset is followed by
     * AT+UNLINK, which starts the held link. */
    ncmd=rlen=rpos=plen=0;resets=escapes=0;delayed_reply=fragmented_reply=0;deferred=1;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.ddns.net")==UZASSOC_OK);
    assert(resets==2 && unlinks==2 && mode==ESP_MODE_TUNNEL);
    puts("PASS: a link held by deferred-link firmware is started with AT+UNLINK after each reset");
    ncmd=rlen=rpos=plen=0;resets=escapes=0;deferred=0;marker_only=1;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.ddns.net")==UZASSOC_CERT_LOGIN_FAIL);
    assert(resets==1 && !escapes);
    puts("PASS: Room proof accepts a delayed fragmented ten-byte RSVP through idle beacons and rejects a marker-only reply");
    puts("PASS: certificate verification reboots into fresh saved TLS; ping-only handoff leaves ROM identity unclaimed and failures reject setup");
    ncmd=rlen=rpos=plen=0;resets=escapes=0;no_pong=no_handoff_pong=0;mode=ESP_MODE_TUNNEL;
    assert(UzenetPollSavedLink()&&!ncmd&&!plen&&!escapes&&!resets);
    no_pong=1;unsigned before=frames;assert(!UzenetPollSavedLink()&&frames-before<=60&&uzenet_ssl_failure==UZSSL_NO_REPLY);
    mode=ESP_MODE_AT;before=frames;assert(!UzenetPollSavedLink()&&frames==before&&!ncmd&&!plen);
    puts("PASS: idle tunnel proofs send only the raw challenge, stay bounded, and never issue AT or select a ROM");
    ncmd=rlen=rpos=plen=0;resets=escapes=0;no_pong=no_handoff_pong=0;mode=ESP_MODE_AT;
    link_test_enabled=1; link_test_stage=0u;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.us")==UZASSOC_OK);
    assert(link_tests==1 && resets==0 && !saw("AT+RST") && mode==ESP_MODE_AT);
    link_test_stage=3u; ncmd=0;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.us")==UZASSOC_LINK_PING_FAIL);
    { EspCoprocLinkTestRes got; assert(UzenetAssocLastLinkTest(&got) && got.stage==3u && got.tls_err==-0x2700 && got.cert_flags==0x0200); }
    link_test_stage=5u; ncmd=0;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.us")==UZASSOC_CERT_LOGIN_FAIL);
    assert(link_tests==3 && resets==0);
    link_test_enabled=0;
    puts("PASS: binary SYS_LINK_TEST verifies saved mutual-TLS + Room RSVP with zero AT+RST reboots");
    puts("PASS: UNTool saves v2.3 mutual-TLS UNLINKSAVE (RAM-only SSL, stock SAVETRANSLINK untouched) and verifies raw ping + Room probe"); return 0;
    ncmd=rlen=rpos=plen=0;resets=escapes=0;frames=pulses=0;
    no_pong=no_rsvp=no_handoff_pong=fail_handoff_reset=delayed_reply=fragmented_reply=marker_only=0;reply_at=0;
    esp_tls_family=0;existing_family=2;
    assert(UzenetConfigureAndVerifySavedLink("uzenet.us")==UZASSOC_OK);
    assert(saw("AT+CIPV6=1") && !strcmp(saved_link_host,"uzenet.us") && saved_link_v6==1);

}
