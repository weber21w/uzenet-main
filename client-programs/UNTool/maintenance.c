#include "uzebox.h"
#include "ui_log.h"
#include "ui_layout.h"
#include "input_keyboard.h"
#include "esp_cfg.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "uzenet_config.h"
#include "uzenet_assoc.h"
#include "diagnostics.h"
#include "untool_version.h"
#include "esp_tools.h"
#include <stdio.h>
#include <string.h>
extern u8 ui_text_shift;
void UiSettingsLoad(void);
u8 UiSettingsSave(u8 shift);
static u16 repair_tick;
static void progress(PGM_P ignored){
 (void)ignored;
 if(UiInProgress()){UiProgressUpdate("Repair saved SSL");UiProgressStats(0,0);}
 else{u16 now;do{now=GetVsyncCounter();}while(now!=GetVsyncCounter());char text[48];
 snprintf_P(text,sizeof(text),PSTR("Checking network %c %us"),"|/-\\"[(now/15)&3],(u16)(now-repair_tick)/60);UiPrint(2,19,text);}

}
static void repair_inner(void){
 char host[UZENET_HOST_BYTES];
 if(!UzenetConfigLoadHost(host))strcpy_P(host,PSTR("uzenet.us"));
 UiClear();UI_PRINT(2,1,UNTOOL_TITLE);UI_PRINT(2,3,"Repair saved SSL setup");UiPrint(2,5,host);
 UI_PRINT(2,7,"Uses installed certificate; no signup or PKI writes");
 UI_PRINT(2,9,"Replaces saved server/SSL settings; restarts ESP");
 UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Repair  (B)[2] Cancel");
 if(InputChooseAB()&BTN_B)return;
 repair_tick=GetVsyncCounter();
 EspUartReopen(g_cfg.at_baud);
 if(!EspAtEnsureCommandMode()){UI_LOG_CLEAR("AT unavailable: use UART diagnostics");UiLogWait();return;}
 if(!EspAtFirmwareCurrent()){UI_LOG_CLEAR("Custom firmware required: Install Uzenet FW");UiLogWait();return;}
 if(!EspAtWifiConnected()){UI_LOG_CLEAR("No station IP: run WiFi setup first");UiLogWait();return;}
 EspAtResult reply;char command[72];
 UI_LOG_CLEAR("Repair: check DNS / TCP first");
 snprintf_P(command,sizeof(command),PSTR("AT+CIPDOMAIN=\"%s\",2"),host);
 if(!EspAtRunRaw(command,600,&reply)||!reply.dns_valid){
  DiagRecord(DIAG_START,10,0,0);
  UI_LOG_ADD("DNS resolution not verified; saved settings unchanged");UiLogWait();return;
 }
 DiagRecord(DIAG_START,10,1,0);
 (void)EspAtRun_P(PSTR("AT+CIPCLOSE"),120,&reply);
 if(!EspAtRun_P(PSTR("AT+SYSSTORE=0"),120,&reply)||!EspAtRun_P(PSTR("AT+CIPMUX=0"),120,&reply)||!EspAtRun_P(PSTR("AT+CIPMODE=0"),120,&reply)){
  UI_LOG_ADD("AT transport setup failed; see trace");UiLogWait();return;
 }
 snprintf_P(command,sizeof(command),PSTR("AT+CIPSTART=\"TCP\",\"%s\",34567"),host);
 if(!EspAtRunRaw(command,600,&reply)||!(reply.tcp_connected&1)||
    !EspAtRun_P(PSTR("AT+CIPSTATUS"),120,&reply)||!(reply.tcp_connected&2)){
  (void)EspAtRun_P(PSTR("AT+CIPCLOSE"),120,&reply);
  DiagRecord(DIAG_START,11,0,0);
  UI_LOG_ADD("DNS passed; TCP connection not verified");UI_LOG_ADD("Check server port / network; TLS not tested");UiLogWait();return;
 }
 DiagRecord(DIAG_START,11,1,0);
 if(!EspAtRun_P(PSTR("AT+CIPCLOSE"),120,&reply)){UI_LOG_ADD("TCP close failed; reset before repair");UiLogWait();return;}
 UiProgressBegin();esp_apply_progress=progress;
 UzenetAssocResult result=UzenetConfigureAndVerifySavedLink(host);
 esp_apply_progress=0;UiProgressEnd();
 DiagRecord(DIAG_START,12,result,0);
 UI_LOG_CLEAR("Saved SSL repair result");UiLogAdd_P(UzenetAssocResultText_P(result));
 if(result==UZASSOC_OK){g_cfg.at_baud=9600UL;UI_LOG_ADD("Existing certificate worked; no guest created");}
 else{
  UI_LOG_ADD("DNS/TCP passed; SSL configuration/proof failed");
  UI_LOG_ADD("Certificate left unchanged");
  UI_LOG_ADD("If never enrolled: Account / register");
  UI_LOG_ADD("Otherwise: Device summary / Remote Help");
 }
 UiLogWait();
}
void DisplayRun(void){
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
void SummaryRun(void){
 u8 r[8],mode=0,ip[4]={0},failure=0,have_result=0,have_ip=0,have_fw=0,flash=255,maintenance_stage=0,maintenance_result=0;u32 firmware=0;
 for(u16 i=0;i<DiagCount();i++)if(DiagRead(i,r)){
  u16 value=(u16)r[5]|(u16)r[6]<<8;
  if(r[2]==DIAG_START){
   if(r[3]==0){have_ip=have_fw=have_result=mode=0;firmware=0;}
   if(r[3]==2){firmware=(firmware&0xffff0000UL)|value;have_fw|=1;}
   if(r[3]==3){firmware=(firmware&65535UL)|((u32)value<<16);have_fw|=2;}
   if(r[3]==6)mode=r[4];
   if(r[3]==7){ip[0]=r[5];ip[1]=r[6];have_ip=1;}
   if(r[3]==8){ip[2]=r[5];ip[3]=r[6];}
   if(r[3]==9)flash=r[4];
   if(r[3]>=10&&r[3]<=12){maintenance_stage=r[3];maintenance_result=r[4];}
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
 UI_PRINT(2,17,"Snapshot is shared through Remote Help trace");
 UI_PRINT(2,UI_FOOTER_Y,"(X)[3] Remote Help  (B)[2] Tools");
 u16 key;do{WaitVsync(1);key=InputMenu();}while(!(key&(BTN_X|BTN_B)));
 while(InputPad()&(BTN_X|BTN_B))WaitVsync(1);
 if(key&BTN_X)EspToolLaunch(ESP_TOOL_HELP);
}

void RepairRun(void){esp_apply_progress=progress;repair_inner();esp_apply_progress=0;}
