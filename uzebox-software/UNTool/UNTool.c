#include "uzebox.h"
#include "platform_uart.h"
#include "platform_sd.h"
#include "esp_cfg.h"
#include "esp_hw.h"
#include "esp_recovery.h"
#include "esp_rom.h"
#include "esp_at_cmd.h"
#include "esp_wifi_scan.h"
#include "ui_log.h"
#include "input_text.h"
#include "uzenet_config.h"
#include "uzenet_cert.h"
#include "uzenet_ca.h"
#include "uzenet_enroll.h"
#include "uzenet_assoc.h"
#include <stdio.h>
#include <string.h>

static u8 menu_sel;
static char uzenet_host[UZENET_HOST_BYTES];

static void wait_a(void){
	while(ReadJoypad(0)&BTN_A) WaitVsync(1);
	while(!(ReadJoypad(0)&BTN_A)) WaitVsync(1);
	while(ReadJoypad(0)&BTN_A) WaitVsync(1);
}

static PGM_P rec_text_P(EspRecoveryResult r){
	switch(r){
		case ESP_REC_OK: return PSTR("OK");
		case ESP_REC_SYNC_FAIL: return PSTR("ROM sync failed");
		case ESP_REC_FILE_FAIL:
			if(EspRecoveryLastFwCheck()!=ESP_FW_OK) return EspFwCheckText_P(EspRecoveryLastFwCheck());
			return PSTR("SD file failed");
		case ESP_REC_FLASH_BEGIN_FAIL: return PSTR("Flash begin failed");
		case ESP_REC_FLASH_DATA_FAIL: return PSTR("Flash data failed");
		case ESP_REC_FLASH_END_FAIL: return PSTR("Flash end failed");
		case ESP_REC_AT_FAIL: return PSTR("AT probe failed");
		case ESP_REC_CONFIG_FAIL: return PSTR("Config failed");
		default: return PSTR("Failed");
	}
}

static void progress_log(const char* msg,u16 cur,u16 total){
	char b[30];
	if(total){
		sprintf_P(b,PSTR("%s %u/%u"),msg,cur,total);
		UiLogAdd(b);
	}else{
		UiLogAdd(msg);
	}
}

static void draw_menu_item(u8 y,u8 item,PGM_P label){
	char text[29];
	text[0]=(menu_sel==item)?'>':' ';
	text[1]=' ';
	UiCopy_P(&text[2],sizeof(text)-2,label);
	UiPrint(2,y,text);
}

static void draw_main_menu(void){
	char b[32];
	u8 y=3;
	UiClear();
	UI_PRINT(2,1,"ESP8266 Setup/Recovery");
	sprintf_P(b,PSTR("SSID: %.20s"),g_cfg.ssid);
	UiPrint(2,2,b);
	draw_menu_item(y++,0,PSTR("Enroll / Repair UzeNet"));
	draw_menu_item(y++,1,PSTR("UzeNet Host (Advanced)"));
	draw_menu_item(y++,2,PSTR("Scan/Select WiFi"));
	draw_menu_item(y++,3,PSTR("Edit SSID"));
	draw_menu_item(y++,4,PSTR("Edit PASS"));
	draw_menu_item(y++,5,PSTR("Edit/Clear BSSID"));
	draw_menu_item(y++,6,PSTR("Probe AT Baud"));
	draw_menu_item(y++,7,PSTR("Apply Defaults"));
	draw_menu_item(y++,8,PSTR("ROM Info"));
	draw_menu_item(y++,9,PSTR("Validate Embedded FW"));
	draw_menu_item(y++,10,PSTR("Flash Firmware"));
	draw_menu_item(y++,11,PSTR("Full Recovery"));
	draw_menu_item(y++,12,PSTR("Boot Flash Mode"));
	draw_menu_item(y++,13,PSTR("Boot Normal"));
	draw_menu_item(y++,14,PSTR("Config Status"));
	draw_menu_item(y++,15,PSTR("Toggle Open Net"));
	draw_menu_item(y++,16,PSTR("Toggle CIPMUX"));
	draw_menu_item(y++,17,PSTR("Toggle Server"));
}

static void show_cfg_status(void){
	char b[32];
	char flash_name[5];
	UiClear();
	UI_PRINT(2,2,"Setup Config");
	if(g_cfg_loaded_from_sd) UI_PRINT(2,5,"Loaded: SD");
	else UI_PRINT(2,5,"Loaded: defaults");
	if(g_cfg_dirty) UI_PRINT(2,6,"Runtime changes: YES");
	else UI_PRINT(2,6,"Runtime changes: NO");
	if(g_cfg.open_network) UI_PRINT(2,8,"Open network: YES");
	else UI_PRINT(2,8,"Open network: NO");
	if(g_cfg.bssid[0]){
		sprintf_P(b,PSTR("BSSID: %s"),g_cfg.bssid);
		UiPrint(2,7,b);
	}else{
		UI_PRINT(2,7,"BSSID: automatic");
	}
	sprintf_P(b,PSTR("AT baud: %lu"),(unsigned long)g_cfg.at_baud);
	UiPrint(2,9,b);
	sprintf_P(b,PSTR("ROM baud cfg: %lu"),(unsigned long)g_cfg.rom_baud);
	UiPrint(2,10,b);
	UI_PRINT(2,11,"ROM upload: 115200");
	UiCopy_P(flash_name,sizeof(flash_name),EspLayoutName_P(g_cfg.flash_size));
	sprintf_P(b,PSTR("Flash: %s"),flash_name);
	UiPrint(2,12,b);
	sprintf_P(b,PSTR("UzeNet: %.20s"),uzenet_host);
	UiPrint(2,14,b);
	UI_PRINT(2,15,"Identity: ESP client certificate");
	UI_PRINT(2,17,"WiFi edits are runtime-only");
	UI_PRINT(2,18,"UzeNet host is saved in ESP flash");
	UI_PRINT(2,UI_FOOTER_Y,"Press A");
	wait_a();
}

static void show_save_result(PGM_P title,u8 ok){
	UiClear();
	UiPrint_P(2,2,title);
	if(ok) UI_PRINT(2,5,"Saved setup preference");
	else UI_PRINT(2,5,"Invalid value / EEPROM failed");
	UI_PRINT(2,UI_FOOTER_Y,"Press A");
	wait_a();
}

static void edit_uzenet_host(void){
	char edited[UZENET_HOST_BYTES];
	memcpy(edited,uzenet_host,sizeof(edited));
	if(!InputText(edited,sizeof(edited),0)) return;
	u8 ok=UzenetConfigSaveHost(edited);
	if(ok) memcpy(uzenet_host,edited,sizeof(uzenet_host));
	show_save_result(PSTR("UzeNet Host"),ok);
}


static u8 probe_status(u32 baud,u8 attempt,u8 attempts,
		const char* sample,u16 rx_bytes){
	char b[72];
	sprintf_P(b,PSTR("Testing %-7lu  attempt %u/%u               "),
		(unsigned long)baud,attempt,attempts);
	UiPrint(2,5,b);
	if(sample && sample[0])
		sprintf_P(b,PSTR("RX %u bytes: %-31.31s          "),rx_bytes,sample);
	else
		sprintf_P(b,PSTR("RX %u bytes: (waiting)                    "),rx_bytes);
	UiPrint(2,7,b);
	return (ReadJoypad(0)&BTN_B)?0:1;
}

static u8 probe_with_screen(u32* baud){
	UiClear();
	UI_PRINT(2,1,"Probe ESP8266 AT Baud");
	UI_PRINT(2,3,"Live serial response:");
	UI_PRINT(2,10,"B=abort; automatic timeout is about 9 seconds");
	return EspProbeAtBaudEx(baud,probe_status);
}

static void do_probe(void){
	u32 baud;
	char b[48];
	u8 found=probe_with_screen(&baud);
	if(found){
		sprintf_P(b,PSTR("Detected %lu baud"),(unsigned long)baud);
		UiPrint(2,13,b);
		g_cfg.at_baud=baud;
	}else if(EspProbeWasCancelled()){
		UI_PRINT(2,13,"Probe cancelled");
	}else if(EspProbeSawData()){
		UI_PRINT(2,13,"Serial data seen, but no valid AT/OK response");
		UI_PRINT(2,14,"ESP may be in transparent mode or using bad framing");
	}else{
		UI_PRINT(2,13,"No serial bytes received");
		UI_PRINT(2,14,"Check ESP power, normal boot, RX/TX crossing, and ground");
	}
	UI_PRINT(2,UI_FOOTER_Y,"Press A");
	wait_a();
}

static void do_wifi_scan(void){
	EspAtResult result;
	u32 baud=g_cfg.at_baud;
	EspUartReopen(baud);
	if(!EspAtRun_P(PSTR("AT"),60,&result)){
		if(!probe_with_screen(&baud)){
			if(EspProbeWasCancelled()) UI_PRINT(2,13,"Scan cancelled");
			else UI_PRINT(2,13,"Cannot scan without an AT response");
			UI_PRINT(2,UI_FOOTER_Y,"Press A");
			wait_a();
			return;
		}
	}
	g_cfg.at_baud=baud;
	if(EspWifiScanSelect(baud,g_cfg.ssid,g_cfg.bssid,
			&g_cfg.open_network))
		EspCfgChanged();
}

static void do_apply(void){
	UI_LOG_CLEAR("Apply Defaults");
	if(EspApplyDefaults()) UI_LOG_ADD("OK");
	else UI_LOG_ADD("Failed");
	UiLogWait();
}

static void do_rom_info(void){
	u32 reg;
	u32 fid;
	const EspFlashLayout* detected;
	char b[32];
	UI_LOG_CLEAR("ROM Info");
	EspBootFlash();
	UI_LOG_ADD("Boot flash");
	EspUartReopen(115200UL);
	UI_LOG_ADD("UART 115200");
	if(!EspRomSync(115200UL)){
		UI_LOG_ADD("ROM sync failed");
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
			if(g_cfg.flash_size!=detected->id){
				g_cfg.flash_size=detected->id;
				EspCfgChanged();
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
		sprintf_P(b,PSTR("ROM %02X/%02X"),EspRomLastStatus(),EspRomLastError());
		UiLogAdd(b);
	}
	UiLogWait();
}

static void do_validate_fw(void){
	const EspFlashLayout* layout=EspGetLayout(g_cfg.flash_size);
	EspFirmwareInfo info;
	EspFwCheckResult fw;
	char b[32];
	char name[5];
	UI_LOG_CLEAR("Validate Embedded FW");
	UiCopy_P(name,sizeof(name),EspLayoutName_P(layout->id));
	sprintf_P(b,PSTR("Flash %s"),name);
	UiLogAdd(b);
	fw=EspValidateFirmware(&info,layout);
	UiLogAdd_P(EspFwCheckText_P(fw));
	if(fw==ESP_FW_OK){
		sprintf_P(b,PSTR("ESP-AT %s"),info.version); UiLogAdd(b);
		sprintf_P(b,PSTR("Image %lu bytes"),(unsigned long)info.image_size); UiLogAdd(b);
		UiLogAdd_P(PSTR("Slot 4 MiB fixed"));
		UiLogAdd_P(PSTR("UZE 4256768 bytes"));
	}
	UiLogWait();
}

static void do_flash_only(void){
	EspRecoveryResult r;
	UI_LOG_CLEAR("Flash Firmware");
	EspBootFlash();
	UI_LOG_ADD("Boot flash");
	EspUartReopen(115200UL);
	UI_LOG_ADD("UART 115200");
	if(!EspRomSync(115200UL)){
		UI_LOG_ADD("ROM sync failed");
		UiLogWait();
		return;
	}
	{
		u32 fid;
		const EspFlashLayout* detected;
		char b[32];
		if(EspRomFlashId(&fid)){
			detected=EspDetectLayoutFromFlashId(fid);
			if(detected){
				g_cfg.flash_size=detected->id;
				{
					char name[5];
					UiCopy_P(name,sizeof(name),EspLayoutName_P(detected->id));
					sprintf_P(b,PSTR("Flash %s"),name);
				}
				UiLogAdd(b);
			}
		}
	}
	if(g_cfg.fast_rom && g_cfg.rom_baud!=115200UL)
		UI_LOG_ADD("ROM baud fixed 115200");
	r=EspFlashFirmwareFromSd(progress_log);
	UI_LOG_ADD("---------------");
	UiLogAdd_P(rec_text_P(r));
	if(r==ESP_REC_FLASH_BEGIN_FAIL || r==ESP_REC_FLASH_DATA_FAIL || r==ESP_REC_FLASH_END_FAIL){
		char b[32];
		sprintf_P(b,PSTR("ROM %02X/%02X"),EspRomLastStatus(),EspRomLastError());
		UiLogAdd(b);
	}
	UiLogWait();
}

static void do_enroll_uzenet(void){
	char invite[25]="";
	char account[14];
	char recovery[33];
	char b[48];
	u32 ca_size=0;
	UzenetCaResult ca;
	UzenetEnrollResult er;
	UzenetEnrollInfo info;
	UzenetCertResult cr;
	UzenetCertImages images;
	UzenetAssocResult verify;
	EspAtResult at;

	if(!UzenetConfigHostValid(uzenet_host)){
		UI_LOG_CLEAR("Enroll / Repair"); UI_LOG_ADD("Set UzeNet Host first"); UiLogWait(); return;
	}
	if(!InputInviteCode(invite)) return;
	UI_LOG_CLEAR("Enroll / Repair");
	ca=UzenetCaValidate(UZENET_CA_PATH,&ca_size);
	if(ca!=UZCA_OK){
		UiLogAdd_P(UzenetCaResultText_P(ca));
		UI_LOG_ADD("Copy server UZCA.BIN to SD root"); UiLogWait(); return;
	}
	sprintf_P(b,PSTR("Trust roots %lu bytes"),(unsigned long)ca_size); UiLogAdd(b);

	/* A repair may start while SAVETRANSLINK is already in raw passthrough.
	 * Escape it, close the old Room socket, then install both V2 trust roots by
	 * ESP-AT partition name. No ESP ROM-mode reboot is needed for PKI updates. */
	if(!EspAtEnsureCommandMode()){
		UI_LOG_ADD("Could not enter AT command mode"); UiLogWait(); return;
	}
	(void)EspAtRun_P(PSTR("AT+CIPCLOSE"),90,&at);
	ca=UzenetCaInstall(UZENET_CA_PATH,(u16)ca_size,progress_log);
	if(ca!=UZCA_OK){ UiLogAdd_P(UzenetCaResultText_P(ca)); UiLogWait(); return; }
	UI_LOG_ADD("client_ca installed (CA 0/1)");

	UI_LOG_ADD("Securely redeem invitation");
	er=UzenetEnrollDownload(uzenet_host,invite,&info);
	if(er!=UZENROLL_OK){ UiLogAdd_P(UzenetEnrollResultText_P(er)); UiLogWait(); return; }
	UzenetEnrollReadName(&info,account,sizeof(account));
	UzenetEnrollReadRecovery(&info,recovery,sizeof(recovery));
	cr=UzenetCertValidateSpi(UZENET_ENROLL_STAGE_BANK,UzenetEnrollCertAddress(&info),info.cert_len,&images);
	if(cr!=UZCERT_OK){ UI_LOG_ADD("Downloaded credential is invalid"); UiLogWait(); return; }
	sprintf_P(b,PSTR("Account %s"),account); UiLogAdd(b);
	UI_LOG_ADD("Credential staged in SPI RAM");

	/* Write complete ESP-AT v2.3 PKI images directly into the named partitions.
	 * The private key never touches the SD card or AVR SRAM as a whole. */
	cr=UzenetCertInstallSpi(UZENET_ENROLL_STAGE_BANK,&images,progress_log);
	if(cr!=UZCERT_OK){ UiLogAdd_P(UzenetCertResultText_P(cr)); UiLogWait(); return; }
	UI_LOG_ADD("client_cert + client_key installed");

	UI_LOG_ADD("Save and verify mutual-TLS link");
	verify=UzenetConfigureAndVerifySavedLink(uzenet_host);
	if(verify!=UZASSOC_OK){
		UiLogAdd_P(UzenetAssocResultText_P(verify));
		UI_LOG_ADD("Same invite can safely retry"); UiLogWait(); return;
	}
	g_cfg.at_baud=9600UL;

	UiClear();
	UI_PRINT(2,2,"UZENET SETUP COMPLETE");
	sprintf_P(b,PSTR("Account: %s"),account); UiPrint(2,5,b);
	if(recovery[0]){
		UI_PRINT(2,8,"Write down this recovery code:");
		UiPrint(2,10,recovery);
		UI_PRINT(2,13,"The invitation is now consumed.");
	}else{
		UI_PRINT(2,8,"Device credential installed.");
		UI_PRINT(2,10,"Account recovery code is unchanged.");
		UI_PRINT(2,13,"The device invitation is consumed.");
	}
	UI_PRINT(2,14,"Future games use saved TLS passthrough.");
	UI_PRINT(2,UI_FOOTER_Y,"Press A");
	wait_a();
}

static void do_full_recovery(void){
	EspRecoveryResult r;
	UI_LOG_CLEAR("Full Recovery");
	r=EspFullRecovery(progress_log);
	UI_LOG_ADD("---------------");
	UiLogAdd_P(rec_text_P(r));
	if(r==ESP_REC_FLASH_BEGIN_FAIL || r==ESP_REC_FLASH_DATA_FAIL || r==ESP_REC_FLASH_END_FAIL){
		char b[32];
		sprintf_P(b,PSTR("ROM %02X/%02X"),EspRomLastStatus(),EspRomLastError());
		UiLogAdd(b);
	}
	UiLogWait();
}

int main(void){
	UiClear();
	EspUartInit();
	EspHwInit();
	if(!EspSdMount()){
		UI_PRINT(2,2,"SD mount failed");
		UI_PRINT(2,4,"Using defaults");
		WaitVsync(120);
	}
	EspCfgLoadSd();
	if(!UzenetConfigLoadHost(uzenet_host))
		strcpy_P(uzenet_host,PSTR("uzenet.ddns.net"));
	while(1){
		draw_main_menu();
		u16 j=ReadJoypad(0);
		if(j&BTN_UP){
			if(menu_sel) menu_sel--;
			while(ReadJoypad(0)&BTN_UP) WaitVsync(1);
		}
		if(j&BTN_DOWN){
			if(menu_sel<17) menu_sel++;
			while(ReadJoypad(0)&BTN_DOWN) WaitVsync(1);
		}
		if(j&BTN_A){
			while(ReadJoypad(0)&BTN_A) WaitVsync(1);
			switch(menu_sel){
				case 0: do_enroll_uzenet(); break;
				case 1: edit_uzenet_host(); break;
				case 2: do_wifi_scan(); break;
				case 3: if(InputText(g_cfg.ssid,sizeof(g_cfg.ssid),0)) EspCfgChanged(); break;
				case 4: if(InputText(g_cfg.pass,sizeof(g_cfg.pass),1)) EspCfgChanged(); break;
				case 5: if(InputText(g_cfg.bssid,sizeof(g_cfg.bssid),0)) EspCfgChanged(); break;
				case 6: do_probe(); break;
				case 7: do_apply(); break;
				case 8: do_rom_info(); break;
				case 9: do_validate_fw(); break;
				case 10: do_flash_only(); break;
				case 11: do_full_recovery(); break;
				case 12: UiClear(); UI_PRINT(2,2,"Boot flash mode"); EspBootFlash(); UI_PRINT(2,5,"Done"); wait_a(); break;
				case 13: UiClear(); UI_PRINT(2,2,"Boot normal"); EspBootNormal(); UI_PRINT(2,5,"Done"); wait_a(); break;
				case 14: show_cfg_status(); break;
				case 15: g_cfg.open_network^=1; EspCfgChanged(); break;
				case 16: g_cfg.cipmux^=1; EspCfgChanged(); break;
				case 17: g_cfg.server_enable^=1; EspCfgChanged(); break;
			}
		}
		WaitVsync(1);
	}
}
