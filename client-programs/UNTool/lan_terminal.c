#include "vsync_ticks.h"
#include "flash_text.h"
#include "untool_features.h"
#if UNTOOL_LAN_TERMINAL
#include "lan_terminal.h"
#include "../../uzenet-common/lan_terminal.h"
#include "platform_uart.h"
#include "esp_at_cmd.h"
#include "esp_coproc_ctl.h"
#include "esp_hw.h"
#include "esp_cfg.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "untool_version.h"
#include <stdio.h>
#include <string.h>
static void send_frame(uint8_t type,const uint8_t *p,uint8_t n){
 uint8_t wire[LT_WIRE];uint8_t count=lt_encode(wire,type,0,p,n);
 for(uint8_t i=0;i<count;i++)EspUartPut(wire[i]);
}
static u16 lan_ticks(void){return VsyncTicks();}
/* Prompt and Wi-Fi check run before the session buffers exist: the Wi-Fi
 * check is the deepest call chain and must not sit under them. */
static u8 __attribute__((noinline)) lan_start(void){
 UiClear();UI_PRINT(4,1,UNTOOL_TITLE);UI_PRINT(4,3,"LAN terminal uses the physical 644 UART");
 UI_PRINT(4,5,"Browser commands can change ESP settings.");
 UI_PRINT(4,6,"Select End or press B to stop and reboot ESP.");
 UI_PRINT(4,8,"(A) Start  (B) Cancel");
 if(!(InputChooseAB()&BTN_A))return 0;
 esp_time_enabled=0;EspUartReopen(g_cfg.at_baud);
 UI_LOG_CLEAR("Start LAN UART terminal");
 if(!EspAtEnsureCommandMode()||!EspAtWifiConnected()){UI_LOG_ADD("WiFi / AT unavailable; run WiFi setup first");UiLogWait();return 0;}
 return 1;
}
static void __attribute__((noinline)) lan_session(void){
 EspAtResult result;LtDecoder decoder={0};uint8_t peer[4]={0},pending=0,approved=0;u16 prev=InputPad(),start=lan_ticks();u32 received=0,sent=0;
 /* Runtime socket only. Saved SSL autoconnect and certificate stay untouched. */
 (void)EspAtRun_P(PSTR("AT+CIPCLOSE"),120,&result);
 if(!EspAtRun_P(PSTR("AT+CIPMODE=0"),120,&result))goto failed;
 if(!EspCoprocLanStart(8077u)){
  UI_LOG_ADD("LAN terminal firmware is not available");
  UI_LOG_ADD("Requires the LAN-terminal ESP candidate build");goto failed;
 }
 WaitVsync(30);EspUartFlushRx();
 UiClear();UI_PRINT(4,1,UNTOOL_TITLE);UI_PRINT(4,3,"LAN UART terminal: physical RX / TX");
 char text[64];sprintf_P(text,PSTR("Open http://%s:8077"),esp_wifi_ip);UiPrint(4,5,text);
 UI_PRINT(4,7,"Waiting for browser; session expires in 10 minutes");
 UI_PRINT(4,23,"(B) End terminal / reboot saved setup");prev=InputPad(); /* Start held down cannot approve a browser. */
 start=lan_ticks();u32 frames=0;u16 last=start,stats_at=start;
 while(frames<LT_SECONDS*60UL){
  s16 c;u16 budget=256;
  while(budget--&&(c=EspUartGet())>=0){
   if(!lt_feed(&decoder,(u8)c))continue;
   uint8_t *p=decoder.data,n=p[3];
   if(p[0]==LT_END&&n==0)goto closed;
   if(p[0]==LT_PEER&&n==4&&!approved){
    if(!pending||memcmp(peer,p+4,4)){memcpy(peer,p+4,4);pending=1;sprintf_P(text,PSTR("Approve browser at %u.%u.%u.%u?"),peer[0],peer[1],peer[2],peer[3]);UiPrint(4,9,text);UI_PRINT(4,11,"(A) Allow commands  (B) End");}
   }else if(p[0]==LT_INPUT||p[0]==LT_OUTPUT){
    /* Send input literally on TX; return output envelopes for browser delivery.
     * At most one packet per direction is in flight (<160 wire bytes total). */
    if(p[0]==LT_INPUT){for(u8 i=0;i<n;i++)EspUartPut(p[4+i]);}
    else{
     uint8_t wire[LT_WIRE];u16 sequence=(u16)p[1]|(u16)p[2]<<8;u8 count=lt_encode(wire,p[0],sequence,p+4,n);
     for(u8 i=0;i<count;i++)EspUartPut(wire[i]);
    }
    if(p[0]==LT_INPUT)sent+=n;else received+=n;
   }
  }
  u16 now=lan_ticks();frames+=(u16)(now-last);last=now;
  u16 pad=InputPad(),pressed=pad&~prev;prev=pad;
  if(pressed&BTN_B)break;
  if(pending&&(pressed&BTN_A)){send_frame(LT_APPROVE,peer,4);pending=0;approved=1;UI_PRINT(4,11,"Browser approved; commands traverse UART");}
  if((u16)(now-stats_at)>=30){stats_at=now;sprintf_P(text,PSTR("Sent %lu  Received %lu bytes"),(unsigned long)sent,(unsigned long)received);UiPrint(4,14,text);}
  WaitVsync(1);
 }
 send_frame(LT_END,0,0);(void)EspUartDrain(60);
closed:
 UI_LOG_CLEAR("LAN terminal ended");
failed:
 /* A reset exits even if commands changed mode/baud or the browser vanished. */
 EspHwResetNormal();EspUartReopen(9600UL);UI_LOG_ADD("ESP reset; saved setup will reconnect");UiLogWait();
}

/* Out of line: inlined into DIAG's main, its buffers added 200+ bytes to
 * every DIAG action's stack (headroom -62 B with LAN_TERMINAL=1). */
void __attribute__((noinline)) LanTerminalRun(void){if(lan_start())lan_session();}

#endif /* UNTOOL_LAN_TERMINAL */
