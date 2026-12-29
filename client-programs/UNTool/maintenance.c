#include "stack_guard.h"
#include "uzebox.h"
#include "ui_log.h"
#include "ui_layout.h"
#include "input_keyboard.h"
#include "esp_cfg.h"
#include "esp_at_cmd.h"
#include "esp_coproc_ctl.h"
#include "platform_uart.h"
#include "uzenet_config.h"
#include "uzenet_assoc.h"
#include "diagnostics.h"
#include "untool_version.h"
#include "esp_tools.h"
#include "esp_flash_layout.h"
#include "esp_target.h"
#include "esp_hw.h"
#include "esp_rom.h"
#include "diag_hook.h"
#include <stdio.h>
#include <string.h>
extern u8 ui_text_shift;
void UiSettingsLoad(void);
u8 UiSettingsSave(u8 shift);
static u16 repair_tick;
/* The spinner line has its own frame so its buffer is not on the stack
 * while the progress screen formats its statistics. */
static void __attribute__((noinline)) spinner(void){
 u16 now;do{now=GetVsyncCounter();}while(now!=GetVsyncCounter());char text[32];
 snprintf_P(text,sizeof(text),PSTR("Checking network %c %us"),"|/-\\"[(now/15)&3],(u16)(now-repair_tick)/60);UiPrint(2,19,text);
}
static void progress(PGM_P ignored){
 (void)ignored;
 if(UiInProgress()){UiProgressUpdate("Repair saved SSL");UiProgressStats(0,0);}
 else spinner();
}
/* DNS and TCP checks before touching saved settings. Kept apart from
 * repair_inner so the AT result and command buffer are not on the stack
 * during the firmware checks or the SSL configuration that follow. */
static u8 __attribute__((noinline)) repair_network(const char* host){
 EspAtResult reply;char command[72];
 UI_LOG_CLEAR("Repair: check DNS / TCP first");
 snprintf_P(command,sizeof(command),PSTR("AT+CIPDOMAIN=\"%s\",2"),host);
 if(!EspAtRunRaw(command,600,&reply)||!reply.dns_valid){
  DiagRecord(DIAG_START,10,0,0);
  UI_LOG_ADD("DNS resolution not verified; saved settings unchanged");UiLogWait();return 0;
 }
 DiagRecord(DIAG_START,10,1,0);
 (void)EspAtRun_P(PSTR("AT+CIPCLOSE"),120,&reply);
 if(!EspAtRun_P(PSTR("AT+SYSSTORE=0"),120,&reply)||!EspAtRun_P(PSTR("AT+CIPMUX=0"),120,&reply)||!EspAtRun_P(PSTR("AT+CIPMODE=0"),120,&reply)){
  UI_LOG_ADD("AT transport setup failed; see trace");UiLogWait();return 0;
 }
 snprintf_P(command,sizeof(command),PSTR("AT+CIPSTART=\"TCP\",\"%s\",34567"),host);
 if(!EspAtRunRaw(command,600,&reply)||!(reply.tcp_connected&1)||
    !EspAtRun_P(PSTR("AT+CIPSTATUS"),120,&reply)||!(reply.tcp_connected&2)){
  (void)EspAtRun_P(PSTR("AT+CIPCLOSE"),120,&reply);
  DiagRecord(DIAG_START,11,0,0);
  UI_LOG_ADD("DNS passed; TCP connection not verified");UI_LOG_ADD("Check server port / network; TLS not tested");UiLogWait();return 0;
 }
 DiagRecord(DIAG_START,11,1,0);
 if(!EspAtRun_P(PSTR("AT+CIPCLOSE"),120,&reply)){UI_LOG_ADD("TCP close failed; reset before repair");UiLogWait();return 0;}
 return 1;
}
/* Separate UzeNet saved link status: '1' = saved (waits for UzeNet trigger),
 * '0' = none saved; 0 = older/no reply. */
static char __attribute__((noinline)) link_saved_state(void){
 u8 saved=0,state=0;
 if(!EspCoprocLinkStatus(&saved,&state)) return 0;
 esp_unlink[0]=saved?'1':'0';
 esp_unlink[1]=(char)('0'+(state<10u?state:9u));
 return esp_unlink[0];
}
static void __attribute__((noinline)) repair_inner(void){
 char host[UZENET_HOST_BYTES];
 if(!UzenetConfigLoadHost(host))strcpy_P(host,PSTR("uzenet.us"));
 EspUartReopen(g_cfg.at_baud);
 if(!EspAtEnsureCommandMode()){UI_LOG_CLEAR("AT unavailable: use UART diagnostics");UiLogWait();return;}
 for(;;){
  char saved=link_saved_state();
  UiClear();UI_PRINT(2,1,UNTOOL_TITLE);UI_PRINT(2,3,"Saved UzeNet link");UiPrint(2,5,host);
  UI_PRINT(2,7,"Repair: uses the installed certificate; no signup");
  UI_PRINT(2,8,"Saves separate UzeNet link; leaves AT+SAVETRANSLINK");
  UiPrint_P(2,11,saved=='1'?PSTR("UzeNet link saved; starts when a UzeNet game asks"):
                 saved=='0'?PSTR("No UzeNet link saved"):
                 PSTR("Separate link needs current UzeNet firmware"));
  UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Repair  (B)[2] Cancel");
  u16 key;do{WaitVsync(1);key=InputMenu();}while(!(key&(BTN_A|BTN_B)));
  while(InputPad()&(BTN_A|BTN_B))WaitVsync(1);
  if(key&BTN_B)return;
  if(key&BTN_A)break;
 }
 repair_tick=GetVsyncCounter();
 if(!EspAtFirmwareCurrent()){UI_LOG_CLEAR("Custom firmware required: Install Uzenet FW");UiLogWait();return;}
 if(!EspAtWifiConnected()){UI_LOG_CLEAR("No station IP: run WiFi setup first");UiLogWait();return;}
 if(!repair_network(host))return;
 UiProgressBegin();esp_apply_progress=progress;
 UzenetAssocResult result=UzenetConfigureAndVerifySavedLink(host);
 esp_apply_progress=0;UiProgressEnd();
 DiagRecord(DIAG_START,12,result,0);
 UI_LOG_CLEAR("Saved SSL repair result");UiLogAdd_P(UzenetAssocResultText_P(result));
 if(result!=UZASSOC_OK){
  if(UzenetAssocDiagText_P()) UiLogAdd_P(UzenetAssocDiagText_P());
  EspCoprocLinkTestRes lt;
  if(UzenetAssocLastLinkTest(&lt)){
   char dl[48];
   snprintf_P(dl,sizeof(dl),PSTR("LT st=%u T=%c%04X CF=%04X H=%uK"),
    (unsigned)lt.stage,lt.tls_err<0?'-':' ',
    (unsigned)(u16)(lt.tls_err<0?-lt.tls_err:lt.tls_err),
    (unsigned)(u16)lt.cert_flags,(unsigned)(lt.min_heap/1024UL));
   UiLogAdd(dl);
  }
 }
 if(result==UZASSOC_OK){g_cfg.at_baud=9600UL;UI_LOG_ADD("Existing certificate worked; no guest created");}
 else{
  UI_LOG_ADD("DNS/TCP passed; SSL configuration/proof failed");
  UI_LOG_ADD("Certificate left unchanged");
  UI_LOG_ADD("If never enrolled: Account / register");
  UI_LOG_ADD("Otherwise: Device summary / Remote Help");
 }
 UiLogWait();
 /* Repaired: the MAIN SCREEN re-checks the link and the next setup step. */
 if(result==UZASSOC_OK)EspToolLaunch(ESP_TOOL_HOME);
}
void __attribute__((noinline)) DisplayRun(void){
 UiSettingsLoad();u8 previous=ui_text_shift;
 for(;;){
  UiClear();UI_PRINT(0,1,"< LEFT EDGE                          RIGHT EDGE >");
  UI_PRINT(2,3,"Display calibration");
  char line[48];sprintf_P(line,PSTR("Inset: %u columns (default %u)"),ui_text_shift,UI_TEXT_SHIFT);UiPrint(2,5,line);
  UI_PRINT(0,8,"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ");
  UiPrint_P(UI_TEXT_WIDTH-10,10,PSTR("RIGHT EDGE"));
  UI_PRINT(2,13,"Left / Right: adjust   X: default");
  UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Save  (B)[2] Cancel");
  u16 key;do{WaitVsync(1);key=InputMenu();}while(!(key&(BTN_LEFT|BTN_RIGHT|BTN_A|BTN_B|BTN_X)));
  while(InputPad()&(BTN_LEFT|BTN_RIGHT|BTN_A|BTN_B|BTN_X))WaitVsync(1);
  if(key&BTN_B){ui_text_shift=previous;return;}
  if(key&BTN_A){if(UiSettingsSave(ui_text_shift))return;UI_LOG_CLEAR("EEPROM save failed; preview not saved");UiLogWait();}
  if((key&BTN_LEFT)&&ui_text_shift)ui_text_shift--;
  if((key&BTN_RIGHT)&&ui_text_shift<6)ui_text_shift++;
  if(key&BTN_X)ui_text_shift=UI_TEXT_SHIFT;
 }
}
void __attribute__((noinline)) SummaryRun(void){
 u8 r[8],mode=0,ip[4]={0},failure=0,have_result=0,have_ip=0,have_fw=0,flash=255,maintenance_stage=0,maintenance_result=0;u32 firmware=0;
 u16 steps[3]={0,0,0};
 for(u16 i=0;i<DiagCount();i++)if(DiagRead(i,r)){
  u16 value=(u16)r[5]|(u16)r[6]<<8;
  if(r[2]==DIAG_START){
   if(r[3]==0){have_ip=have_fw=have_result=mode=0;firmware=0;steps[0]=steps[1]=steps[2]=0;}
   if(r[3]==2){firmware=(firmware&0xffff0000UL)|value;have_fw|=1;}
   if(r[3]==3){firmware=(firmware&65535UL)|((u32)value<<16);have_fw|=2;}
   if(r[3]==6)mode=r[4];
   if(r[3]==7){ip[0]=r[5];ip[1]=r[6];have_ip=1;}
   if(r[3]==8){ip[2]=r[5];ip[3]=r[6];}
   if(r[3]==9)flash=r[4];
   if(r[3]>=10&&r[3]<=12){maintenance_stage=r[3];maintenance_result=r[4];}
   if(r[3]==13&&r[4]<3)steps[r[4]]=value; /* MAIN SCREEN step times, frames */
  }else if(r[2]==DIAG_RESULT){failure=r[4];have_result=1;}
 }
 UiClear();UI_PRINT(2,1,UNTOOL_TITLE);UI_PRINT(2,3,"Device summary - recorded snapshot");
 char line[72];sprintf_P(line,PSTR("Tool build: %lu"),(unsigned long)UNTOOL_BUILD);UiPrint(2,5,line);
 if(have_fw==3){sprintf_P(line,PSTR("Firmware: %08lx"),(unsigned long)firmware);UiPrint(2,6,line);}else UI_PRINT(2,6,"Firmware: not recorded");
 if(have_ip){sprintf_P(line,PSTR("IPv4: %u.%u.%u.%u"),ip[0],ip[1],ip[2],ip[3]);UiPrint(2,7,line);}else UI_PRINT(2,7,"IPv4: not recorded");
 if(flash!=255){UI_PRINT(2,8,"Detected flash: ");UiPrint_P(18,8,EspLayoutName_P(flash));}else UI_PRINT(2,8,"Flash: not detected (ROM Info reads it)");
 sprintf_P(line,PSTR("Recorded transport: %u (0=? 1=AT 2=TLS 3=ROM)"),mode);UiPrint(2,9,line);
 if(have_result)UiPrint_P(2,11,UzenetSslFailureTextFor(failure));else UI_PRINT(2,11,"SSL result: not recorded");
 if(!have_result)UI_PRINT(2,13,"Next: MAIN SCREEN records startup checks");
 else if(failure==UZSSL_AT_UNAVAILABLE||failure==UZSSL_STATUS_FAILED)UI_PRINT(2,13,"Next: reset ESP / inspect UART trace");
 else if(failure==UZSSL_NO_SOCKET)UI_PRINT(2,13,"No SSL socket: check WiFi, DNS and server");
 else if(failure==UZSSL_NO_REPLY||failure==UZSSL_NO_AUTO_REPLY)UI_PRINT(2,13,"Socket exists; no application reply: Remote Help");
 else UI_PRINT(2,13,"See startup trace for the exact failed stage");
 if(maintenance_stage==12)UiPrint_P(2,14,UzenetAssocResultText_P(maintenance_result));
 else if(maintenance_stage==10&&!maintenance_result)UI_PRINT(2,14,"Last repair: DNS resolution not verified");
 else if(maintenance_stage==11&&!maintenance_result)UI_PRINT(2,14,"Last repair: TCP connection not verified");
 UI_PRINT(2,15,"TLS/certificate cause not inferred from a timeout");
 if(steps[2]){
  /* Seconds after the startup reset: AT answered, WiFi IP, link result. */
  u16 t[3];for(u8 i=0;i<3;i++)t[i]=steps[i]/6u;
  sprintf_P(line,PSTR("Startup s: AT %u.%u  WiFi %u.%u  link %u.%u"),t[0]/10,t[0]%10,t[1]/10,t[1]%10,t[2]/10,t[2]%10);UiPrint(2,16,line);
 }
 UI_PRINT(2,17,"Snapshot is shared through Remote Help trace");
 StackGuardTable(44,3);
 UI_PRINT(2,UI_FOOTER_Y,"(X)[3] Remote Help  (B)[2] Tools");
 u16 key;do{WaitVsync(1);key=InputMenu();}while(!(key&(BTN_X|BTN_B)));
 while(InputPad()&(BTN_X|BTN_B))WaitVsync(1);
 if(key&BTN_X)EspToolLaunch(ESP_TOOL_HELP);
}

/* Setup Config (moved from UN_TOOL's main program, which is out of flash). */
void __attribute__((noinline)) ConfigRun(void){
	char uzenet_host[UZENET_HOST_BYTES];
	if(!UzenetConfigLoadHost(uzenet_host))strcpy_P(uzenet_host,PSTR("uzenet.us"));
	char b[32];
	char flash_name[5];
	UiClear();
	UI_PRINT(2,2,"Setup Config");
	UI_PRINT(2,5,"Unsaved settings");
    UiPrint_P(2,6,(g_cfg_dirty&1)?PSTR("WiFi: edited"):PSTR("WiFi: unedited"));
    if(!EspAtEnsureCommandMode()) UI_PRINT(2,3,"ESP: no AT reply");
    else if(EspAtWifiConnected()) UI_PRINT(2,3,"ESP WiFi: connected");
    else UI_PRINT(2,3,"ESP WiFi: no IP");
    UiPrint_P(2,8,g_cfg.open_network?PSTR("Open WiFi: YES"):PSTR("Open WiFi: NO"));
	if(g_cfg.bssid[0]){
		sprintf_P(b,PSTR("BSSID: %s"),g_cfg.bssid);
		UiPrint(2,7,b);
	}else{
		UI_PRINT(2,7,"BSSID: automatic");
	}
	sprintf_P(b,PSTR("AT baud: %lu"),(unsigned long)g_cfg.at_baud);
	UiPrint(2,9,b);
	UI_PRINT(2,11,"ROM: 115200");
	UiCopy_P(flash_name,sizeof(flash_name),EspLayoutName_P(g_cfg.flash_size));
	sprintf_P(b,PSTR("Flash: %s"),flash_name);
	UiPrint(2,12,b);
	sprintf_P(b,PSTR("UzeNet: %.20s"),uzenet_host);
	UiPrint(2,14,b);
	UI_PRINT(2,15,"Client certificate");
	UI_PRINT(2,17,"WiFi saved in ESP");
	UI_PRINT(2,18,"Edits are temporary");
    UiPrint_P(2,19,g_cfg.cipmux?PSTR("Sockets: multiple"):PSTR("Sockets: single"));
    UiPrint_P(2,20,g_cfg.server_enable?PSTR("TCP listener: enabled"):PSTR("TCP listener: disabled"));
    UiPrint_P(2,21,(g_cfg_dirty&2)?PSTR("Sockets: edited"):PSTR("Sockets reset on reboot"));
    UiLogWait();
}

void __attribute__((noinline)) RepairRun(void){esp_apply_progress=progress;repair_inner();esp_apply_progress=0;}

/* Moved from UNTool.c (menu "ROM Info"); EspBootFlash starts the log. */
void __attribute__((noinline)) RomInfoRun(void){
	u32 reg;
	u32 fid;
	const EspFlashLayout* detected;
	char b[32];
	if(!EspBootFlash()){
		UI_LOG_ADD("E01 ROM sync failed");
		UiLogWait();
		return;
	}
	UI_LOG_ADD("ROM sync OK");
	if(EspRomReadReg(0x60000078UL,&reg)){
		sprintf_P(b,PSTR("UART reg %08lX"),(unsigned long)reg);
		UiLogAdd(b);
	}else{
		UI_LOG_ADD("Read reg failed");
	}
	if(EspRomFlashId(&fid)){
		sprintf_P(b,PSTR("Flash ID %06lX"),(unsigned long)(fid&0xFFFFFFUL));
		UiLogAdd(b);
		detected=EspDetectLayoutFromFlashId(fid);
		if(detected){
            if(DiagFlashDetected)DiagFlashDetected(detected->id);
			if(g_cfg.flash_size!=detected->id){
				g_cfg.flash_size=detected->id;
				EspCfgChanged(0);
			}
			{
				char name[5];
				UiCopy_P(name,sizeof(name),EspLayoutName_P(detected->id));
				sprintf_P(b,PSTR("Detected %s flash"),name);
			}
			UiLogAdd(b);
		}else{
			UI_LOG_ADD("Unknown flash size");
		}
	}else{
		UI_LOG_ADD("Flash ID failed");
		UI_LOG_ADD("Flash ID step:");UiLogAdd_P(EspRomFlashIdStepName());
		sprintf_P(b,PSTR("ROM %02X/%02X"),EspRomLastStatus(),EspRomLastError());
		UiLogAdd(b);
	}
	UiLogWait();
}
