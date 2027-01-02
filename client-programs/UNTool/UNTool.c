#include "vsync_ticks.h"
#include "esp_target.h"
#include "video_sync.h"
#include "input_keyboard.h"
#include "esp_tools.h"
#include "flash_text.h"
#include "esp_console.h"
#include "update.h"
#include "uzebox.h"
#include "platform_uart.h"
#include "platform_sd.h"
#include "platform_spi.h"
#include "esp_cfg.h"
#include "esp_hw.h"
#include "esp_recovery.h"
#include "esp_rom.h"
#include "esp_at_cmd.h"
#include "esp_coproc_ctl.h"
#include "esp_sysflash.h"
#include "esp_wifi_scan.h"
#ifdef ESP_WIFI_STANDALONE
#include "wifi_cfg_import.h"
#endif
#include "ui_log.h"
#include "input_text.h"
#include "uzenet_config.h"
#include "uzenet_cert.h"
#include "uzenet_ca.h"
#include "uzenet_enroll.h"
#include "account_tools.h"
#include "uzenet_assoc.h"
#include "spiram.h"
#include "esp_app_update.h"
#include "esp_extras.h"
#include "untool_version.h"
#include "ram_probe.h"
#include "serial_dump.h"
#include "lan_debug.h"
#include "../UzenetRadio/uzenet_boot_handoff.h"
#ifdef UNTOOL_NETWORK_OTA_TEST
#include "network_ota.h"
#include "network_ota_test_config.h"
#define TOOL_COUNT (35+UNTOOL_LAN_DEBUG)
#else
#define TOOL_COUNT (34+UNTOOL_LAN_DEBUG)
#endif
#include "tool_update_check.h"
#include "bootloader.h"
#include "diagnostics.h"
#include "diag_hook.h"
#include "remote_help_state.h"
#include "esp_mode.h"
#include "connection_status.h"
#include <stdio.h>
#include <string.h>

static u8 menu_cat,cat_sel,menu_sel;
/* Radio return record (RadioReturnReason): offered on the start screen;
 * radio_step opens the step the Radio found missing, on a fresh start only. */
static u8 radio_return,radio_step;
static char uzenet_host[UZENET_HOST_BYTES];
#ifdef ESP_WIFI_STANDALONE
static u8 wait_startup_wifi(void);
static void setup_wifi(void) __attribute__((noinline));
#else
static void setup_wifi(void){EspToolLaunch(ESP_TOOL_WIFI);}
#endif

#ifdef ESP_WIFI_STANDALONE
static void __attribute__((noinline)) ping_target(const char* host){
    char result[32];u16 ms;
    UiPrint(2,11,host);
    UI_PRINT(2,12,"Ping: working...");
    if(EspAtPing(host,&ms)){
        sprintf_P(result,PSTR("Ping: %u ms          "),ms);UiPrint(2,12,result);
    }else UI_PRINT(2,12,"Ping: no reply       ");
}

static void __attribute__((noinline)) do_ping(void){
    char host[UZENET_HOST_BYTES];
    strcpy_P(host,PSTR("1.1.1.1"));
    if(!InputText(host,sizeof(host),0)) return;
    UI_LOG_CLEAR("Ping Target");
    if(!EspAtEnsureCommandMode() || !EspAtWifiConnected()) UI_LOG_ADD("No AT/WiFi connection");
    else ping_target(host);
    UiLogWait();
}
#else
static void do_ping(void){EspToolLaunch(ESP_TOOL_PING);}
#endif

static void AFTER_M80_TABLES show_time(void){
    if(!esp_time_enabled) return;
    UI_PRINT(46,1,"NTP TIME (");
    UiPrint_P(56,1,esp_coproc_tz_min?PSTR("LOC):       "):PSTR("UTC):       "));
    if(esp_time_utc[0]) UiPrint(62,1,(esp_coproc_tz_min&&esp_coproc_local_hhmm[0])?esp_coproc_local_hhmm:esp_time_utc);
    else UI_PRINT(62,1,"waiting");
}



static void progress_log(const char* msg,u16 cur,u16 total){
    UiProgressStats(cur,total);
	if(total){
        UiProgressUpdateCount(msg,cur,total);
	}else{
		UiProgressUpdate(msg);
	}
}

#if defined(ESP_ENROLL_STANDALONE) || defined(ESP_WIFI_STANDALONE)
static void enrollment_status(PGM_P text){
    char message[40];
    UiCopy_P(message,sizeof(message),text);
    UiProgressUpdate(message);
    UiProgressStats(0,0);
}
#endif
#ifdef ESP_ENROLL_STANDALONE
static void crumb(u8 slot,u8 value){SpiRamWriteU8(1,PAIR_CRUMB_BASE+slot,value);}
static void saved_link_status(PGM_P ignored){
    (void)ignored;
    enrollment_status(PSTR("Verify saved TLS link"));
}
static void pki_progress(const char* text,u16 current,u16 total){
    progress_log(text,(current+1023u)>>10,(total+1023u)>>10);
}

#endif

#ifdef UNTOOL_NETWORK_OTA_TEST
#define CAT_FW_COUNT 10
#else
#define CAT_FW_COUNT 9
#endif
#define CAT_CON_COUNT (7+UNTOOL_LAN_DEBUG)
#define CAT_COUNT 6
static const u8 cat_bounds[CAT_COUNT] PROGMEM={
    1,
    1+7,
    1+7+CAT_FW_COUNT,
    1+7+CAT_FW_COUNT+5,
    1+7+CAT_FW_COUNT+5+CAT_CON_COUNT,
    TOOL_COUNT
};
static const char cat_labels[] PROGMEM=
        "WiFi\0"
        "Firmware\0"
        "Account / SSL\0"
        "Console / HW\0"
        "Status / Diag\0";
static const char cat_descriptions[] PROGMEM=
        "Scan, SD import, SSID, ping.\0"
        "Update, install, backup, BL.\0"
        "Register, server, cert, repair.\0"
        "UART, baud, boot, RAM, TV.\0"
        "Summary, config, ROM, trace.\0";
static const char menu_labels[] PROGMEM=
        "MAIN SCREEN\0"
        "WiFi setup\0"
        "Import UZENET.CFG\0"
        "Edit SSID\0"
        "Edit password\0"
        "Edit/Clear BSSID\0"
        "Apply settings\0"
        "Ping Target\0"
        "Update UzeNet FW\0"
        "Install Uzenet FW\0"
        "Validate firmware\0"
        "Update " UNTOOL_TITLE "\0"
        "Upgrade Bootloader\0"
        "BL6 privacy / shell\0"
        "Save ESP flash to SD\0"
        "Restore ESP flash/SD\0"
        "Restore Espressif FW\0"
#ifdef UNTOOL_NETWORK_OTA_TEST
        "Network ESP OTA test\0"
#endif
        "Account / register\0"
        "Use invite code\0"
        "Preferred server\0"
        "Repair saved SSL\0"
        "Import SSL.CRT from SD\0"
        "Raw UART console\0"
        "Probe AT Baud\0"
        "Boot Flash Mode\0"
        "Boot Normal\0"
        "Test SPI RAM\0"
        "Display calibration\0"
        "Timezone / clock\0"
#if UNTOOL_LAN_DEBUG
        "LAN Debug (:6060)\0"
#endif
        "Device summary\0"
        "Config Status\0"
        "ROM Info\0"
        "Startup diagnostics\0"
        "Request Remote Help\0";
static const char menu_descriptions[] PROGMEM=
        "Firmware / saved SSL status.\0"
        "Scan / save WiFi.\0"
        "Import WiFi from SD.\0"
        "Edit WiFi name.\0"
        "Edit WiFi password.\0"
        "Set / clear access point.\0"
        "Apply WiFi/ESP edits.\0"
        "Ping (default 1.1.1.1).\0"
        "Bundled FW; keeps WiFi/cert.\0"
        "Reflash; erases WiFi/certs.\0"
        "Check bundled firmware.\0"
        "Update tool on SD.\0"
        "Open bundled BootJacker.\0"
        "Presence SHOW/HIDE & Boot Shell.\0"
        "Backup; has WiFi/key.\0"
        "Write back ESPBKnnn.BIN.\0"
        "Stock AT 1.7.5; erases ESP.\0"
#ifdef UNTOOL_NETWORK_OTA_TEST
        "Same-image OTA over network.\0"
#endif
        "Register; install cert.\0"
        "Register by invitation.\0"
        "Set server host.\0"
        "Keep cert; repair saved link.\0"
        "Install device cert/key from SD.\0"
        "Send AT / read UART.\0"
        "Find AT baud rate.\0"
        "Start ESP ROM loader.\0"
        "Reboot saved setup.\0"
        "Detect size; test saved samples.\0"
        "Adjust and save TV inset.\0"
        "Set UTC/local timezone.\0"
#if UNTOOL_LAN_DEBUG
        "Reuse BL6 :6060 screen/input.\0"
#endif
        "Review safe startup snapshot.\0"
        "Review pending settings.\0"
        "Read chip / flash IDs.\0"
        "View trace / save SD report.\0"
        "Share safe diagnostics live.\0";

#define MENU_FIRST_ROW 4
static u8 menu_count(void){
    if(!menu_cat) return CAT_COUNT;
    return (u8)(pgm_read_byte(cat_bounds+menu_cat)-pgm_read_byte(cat_bounds+menu_cat-1));
}
/* One row, rewritten in place: never blanked, so moving does not flicker. */
static void draw_menu_row(u8 idx,u8 sel){
    u8 y=(u8)(MENU_FIRST_ROW+idx);
    UiClearRow(y);
    u8 top_cat=!menu_cat && idx;
    PGM_P lbls=top_cat?cat_labels:menu_labels;
    PGM_P dscs=top_cat?cat_descriptions:menu_descriptions;
    u8 item=top_cat?(u8)(idx-1u):menu_cat?(u8)(pgm_read_byte(cat_bounds+menu_cat-1)+idx):0;
    UiPrint_P(UI_SELECTION_TEXT,y,FlashText(lbls,item,255));
    if(idx==sel) UiPrint_P(34,y,FlashText(dscs,item,255));
    UiSelection(y,idx==sel);
}
/* All visible rows on first draw, else only the two that changed. */
static void __attribute__((noinline)) draw_menu_rows(u8 all){
    static u8 shown_sel;
    char b[16];
    u8 count=menu_count(),sel=menu_cat?menu_sel:cat_sel;
    if(all){
        for(u8 i=0;i<count;i++) draw_menu_row(i,sel);
    }else{
        draw_menu_row(shown_sel,sel);
        draw_menu_row(sel,sel);
    }
    shown_sel=sel;
    sprintf_P(b,PSTR("%2u of %u"),(unsigned)sel+1u,(unsigned)count);
    UiPrint((u8)(UI_TEXT_WIDTH-4-strlen(b)),23,b);
}

/* Keep menu/startup out of main to fit around Mode 80 aligned video tables. */
static void __attribute__((noinline)) draw_main_menu(void){
	char b[32];
	UiClear();
    UI_PRINT(2,1,UNTOOL_TITLE);
    UI_PRINT(2,2,"======================================================================================");
    UI_PRINT(2,22,"======================================================================================");
    if(menu_cat) UiPrint_P(2,3,FlashText(cat_labels,(u8)(menu_cat-1u),255));
    else UI_PRINT(2,3,"Tools");
    UI_PRINT(2,23,"[Arrows] Move  (A)[1] Select  (B)[2] ");
    UiPrint_P(39,23,menu_cat?PSTR("Tools"):PSTR("MAIN SCREEN"));
    show_time();
	sprintf_P(b,PSTR("Draft: %.20s"),g_cfg.ssid);
	UiPrint(20,3,b);
    draw_menu_rows(1);
}


#ifndef ESP_ENROLL_STANDALONE
static void show_save_result(PGM_P title,u8 ok){
	UiClear();
	UiPrint_P(2,2,title);
	if(ok) UI_PRINT(2,5,"Saved");
	else UI_PRINT(2,5,"Invalid / EEPROM error");
	UiLogWait();
}
#endif

static void __attribute__((noinline)) AFTER_M80_TABLES edit_uzenet_host(void){
	char edited[UZENET_HOST_BYTES];
	memcpy(edited,uzenet_host,sizeof(edited));
	if(!InputText(edited,sizeof(edited),0)) return;
	u8 ok=UzenetConfigSaveHost(edited);
	if(ok) memcpy(uzenet_host,edited,sizeof(uzenet_host));
#ifdef ESP_ENROLL_STANDALONE
	/* The server screen is shown again: only a failure needs a stop. */
	if(!ok){ UI_LOG_CLEAR("UzeNet Host"); UI_LOG_ADD("Invalid / EEPROM error"); UiLogWait(); }
#else
	show_save_result(PSTR("UzeNet Host"),ok);
#endif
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
	sprintf_P(b,PSTR("RX bytes: %-10lu"),(unsigned long)EspUartRxCount());
	UiPrint(2,8,b);
	return (InputMenu()&BTN_B)?0:1;
}

static u8 probe_with_screen(u32* baud){
	UiClear();
	UI_PRINT(2,1,"Probe " ESP_TARGET_NAME " AT Baud");
	UI_PRINT(2,3,"Serial RX:");
	UI_PRINT(2,10,"(B)[2] Abort (~20s)");
	return EspProbeAtBaudEscaped(baud,probe_status);
}

static void __attribute__((noinline)) do_probe(void){
	u32 baud;
	char b[48];
	u8 found=probe_with_screen(&baud);
	if(found){
		sprintf_P(b,PSTR("Detected %lu baud"),(unsigned long)baud);
		UiPrint(2,13,b);
		g_cfg.at_baud=baud;
		(void)EspAtFirmwareCurrent();
	}else if(EspProbeWasCancelled()){
		UI_PRINT(2,13,"Probe cancelled");
	}else if(EspProbeSawData()){
		UI_PRINT(2,13,"Data seen; no AT/OK");
		UI_PRINT(2,14,"Check mode/baud");
	}else{
		UI_PRINT(2,13,"No RX bytes");
		UI_PRINT(2,14,"Check power/wiring/boot");
	}
	UiLogWait();
}

/* Probe buffers must be gone before entering scan/parse/list call chains. */
static u8 __attribute__((unused,noinline)) prepare_wifi_scan(u32* baud){
    EspAtResult result;
    EspUartReopen(*baud);
    if(!EspAtRun_P(PSTR("AT"),60,&result)){
        if(!probe_with_screen(baud)){
            if(EspProbeWasCancelled()) UI_PRINT(2,13,"Scan cancelled");
            else UI_PRINT(2,13,"Scan needs AT reply");
            UiLogWait();return 0;
        }
    }
    return 1;
}
static u8 __attribute__((unused,noinline)) do_wifi_scan(void){
    u32 baud=g_cfg.at_baud;
    if(!prepare_wifi_scan(&baud))return 0;
    g_cfg.at_baud=baud;
    if(!EspWifiScanSelect(baud,g_cfg.ssid,g_cfg.bssid,&g_cfg.open_network))return 0;
    EspCfgChanged(1);return 1;
}

#ifdef ESP_WIFI_STANDALONE
static void __attribute__((noinline)) do_apply(void){
	UI_LOG_CLEAR("Apply Defaults");
	UiProgressBegin();
    esp_apply_progress=enrollment_status;
	u8 ok=EspApplyDefaults();
    esp_apply_progress=0;
    UiProgressEnd();
    if(ok){ UI_LOG_ADD("WiFi saved; options applied"); }
    else { UI_LOG_ADD("Failed at:"); UiLogAdd_P(EspWifiStepName()); }
	UiLogWait();
}
#else
static void do_apply(void){EspToolLaunch(ESP_TOOL_APPLY);}
#endif

/* ROM Info runs in DIAG (ESP_TOOL_ROM_INFO) to keep this program in flash. */
static void do_rom_info(void){EspToolLaunch(ESP_TOOL_ROM_INFO);}

/* Validate firmware runs in INSTALL (ESP_TOOL_VALIDATE) to keep main in flash. */
static void do_validate_fw(void){EspToolLaunch(ESP_TOOL_VALIDATE);}

static u8 do_flash_only(void){EspToolLaunch(ESP_TOOL_INSTALL);return 0;}

#ifndef ESP_CONSOLE_STANDALONE
#ifdef UNTOOL_NETWORK_OTA_TEST
static void do_network_ota(void){
    UI_LOG_CLEAR("Network ESP OTA: controlled test");
    UI_LOG_ADD("Reinstall firmware 1c2b813c over network");
    UI_LOG_ADD("ESP downloads directly; no SD image");
    UI_LOG_ADD("WiFi and certificate retained");
    UI_LOG_ADD("HTTP test; not authenticated OTA");
    UI_LOG_ADD("Keep power on; no cancel after start");
    UI_LOG_ADD("(A)[1] Start   (B)[2] Cancel");
    if(InputChooseAB()&BTN_B)return;
    esp_time_enabled=0;esp_time_utc[0]=0;
    UiProgressBegin();
    u8 result=EspNetworkOta(PSTR(NETOTA_TEST_HOST),NETOTA_TEST_PORT,PSTR(NETOTA_TEST_URL),NETOTA_TEST_BUILD);
    UiProgressEnd();UI_LOG_CLEAR("Network ESP OTA result");
    static const char results[] PROGMEM=
        "OTA complete; saved SSL verified\0"
        "Preflight failed: firmware/IP/AT\0"
        "Bench image server not reachable\0"
        "USEROTA rejected or prompt missing\0"
        "ESP rejected OTA; inspect before retry\0"
        "OTA outcome unknown: do not retry/reset\0"
        "OTA finished; firmware ID not verified\0"
        "OTA finished; saved SSL not ready";
    UiPrint_P(2,5,FlashText(results,result,7));
    UI_PRINT(2,7,"Firmware/certificate setup not repeated");
    UiLogWait();
}
#endif

static void do_update_app(void){EspToolLaunch(ESP_TOOL_APP_UPDATE);}

#endif

/* Volatile writes keep entered passwords out of reusable stack memory. */
#ifdef ESP_ENROLL_STANDALONE
/* Acceptance is explicit and scoped to this enrollment attempt. */
static u8 enrollment_agreement(void){
    UzenetEnrollSetAgreement(0);
    UiClear(); UI_PRINT(2,1,"UzeNet agreement: " UZENET_AGREEMENT_VERSION);
    UI_PRINT(2,3,"UzeNet is an open-source, community-run project provided for fun,");
    UI_PRINT(2,4,"learning, and recreational use.");
    UI_PRINT(2,6,"I agree not to use UzeNet for unlawful, malicious, abusive,");
    UI_PRINT(2,7,"fraudulent, or other harmful purposes. This includes unauthorized");
    UI_PRINT(2,8,"access, attacks, harassment, spam, and misuse of third-party services.");
    UI_PRINT(2,10,"I understand and agree that network activity on or through UzeNet is");
    UI_PRINT(2,11,"logged for operating and securing the service and investigating abuse.");
    UI_PRINT(2,12,"Records may link my account and devices to connection times, IP");
    UI_PRINT(2,13,"addresses, destinations, ports, and outcomes.");
    UI_PRINT(2,15,"Logging records activity and connection metadata; it does not promise");
    UI_PRINT(2,16,"capture of every packet or the contents of pages, messages, or forms.");
    UI_PRINT(2,17,"Records are subject to configured storage and retention limits, and");
    UI_PRINT(2,18,"older records are deleted or recycled.");
    UI_PRINT(2,20,"Misuse may result in suspension or termination of access.");
    UI_PRINT(2,22,"(A)[1] Agree and request certificate   (B)[2] Cancel");
    if(InputChooseAB()&BTN_B) return 0;
    UzenetEnrollSetAgreement(1);
    return 1;
}

static void account_clear(void* data,u16 len){
    volatile u8* p=data;
    while(len--) *p++=0;
}

static u8 account_input(char* text,u8 size,u8 hidden,PGM_P title){
    text[0]=0;
    return InputTextPrompt(text,size,hidden,title) && text[0];
}

/* Return 0 on cancellation; errors and successes use the common enrollment UI. */
static u8 __attribute__((noinline)) AFTER_M80_TABLES account_enroll(u8 signup,UzenetEnrollInfo* info,
    UzenetEnrollResult* result,char* recovery){
    struct {
        union { char email[255]; struct { char password[129],confirm[129]; } auth; } work;
        char token[44],name[14],code[9];
    } entry;
    UzenetEnrollResult er=UZENROLL_BAD_REPLY;
    u8 complete=0;
    memset(&entry,0,sizeof(entry)); recovery[0]=0;
    if(signup){
        if(!account_input(entry.work.email,sizeof(entry.work.email),0,PSTR("Signup: email address"))) goto done;
        UiProgressBegin();
        er=UzenetAccountRequest(uzenet_host,PSTR("EMAIL"),entry.work.email,0,0,0,info);
        UiProgressEnd();
        if(er!=UZENROLL_EMAIL_SENT) goto received;
        SpiRamReadInto(UZENET_ENROLL_STAGE_BANK,UzenetEnrollCertAddress(info),entry.token,43);
        entry.token[43]=0;
        if(!account_input(entry.code,sizeof(entry.code),0,PSTR("Enter 8-digit email code"))) goto done;
    }
    if(!account_input(entry.name,sizeof(entry.name),0,PSTR("UzeNet player name (1-13)"))) goto done;
    if(!account_input(entry.work.auth.password,sizeof(entry.work.auth.password),1,
        signup?PSTR("Create password (10-128)"):PSTR("UzeNet account password"))) goto done;
    if(signup){
        if(!account_input(entry.work.auth.confirm,sizeof(entry.work.auth.confirm),1,PSTR("Confirm account password"))) goto done;
        if(strcmp(entry.work.auth.confirm,entry.work.auth.password)){
            UI_LOG_CLEAR("Signup"); UI_LOG_ADD("Passwords do not match"); UiLogWait(); goto done;
        }
    }
    UiProgressBegin();
    er=signup?UzenetAccountRequest(uzenet_host,PSTR("SIGNUP"),entry.token,entry.code,entry.name,entry.work.auth.password,info):
        UzenetAccountRequest(uzenet_host,PSTR("LOGIN"),entry.name,entry.work.auth.password,0,0,info);
    UiProgressEnd();
    account_clear(&entry.work,sizeof(entry.work));
    if(er==UZENROLL_PAIR_STARTED && info->cert_len==43){
        UzenetEnrollReadRecovery(info,recovery,33);
        SpiRamReadInto(UZENET_ENROLL_STAGE_BANK,UzenetEnrollCertAddress(info),entry.token,43);
        entry.token[43]=0;
        if(recovery[0]){
            UiClear(); UI_PRINT(2,2,"Account created - save this code");
            UiPrint(2,5,recovery); UI_PRINT(2,8,"Use it for account recovery.");
            UI_PRINT(2,11,"(A)[1] Saved - install certificate"); InputWaitA();
        }
        entry.work.email[0]=0;
        if(!InputTextPrompt(entry.work.email,41,0,PSTR("NAME THIS DEVICE (optional)"))) goto done;
        if(entry.work.email[0]){
            UiProgressBegin();
            er=UzenetAccountRequest(uzenet_host,PSTR("NAME"),entry.token,entry.work.email,0,0,info);
            UiProgressEnd();
            if(er!=UZENROLL_PAIR_STARTED) goto received;
        }
        UiProgressBegin();
        er=UzenetPairRequest(uzenet_host,entry.token,info);
        UiProgressEnd();
    }else if(er==UZENROLL_PAIR_STARTED) er=UZENROLL_BAD_REPLY;
received:
    complete=1; *result=er;
done:
    account_clear(&entry,sizeof(entry));
    return complete;
}

#endif

#ifndef ESP_ENROLL_STANDALONE
static void do_enroll_uzenet(u8 pairing){
    EspToolLaunch(pairing?ESP_TOOL_REGISTER:ESP_TOOL_INVITE);
}
#else
/* Enrollment phases in separate frames. Each network step runs with only the
 * state that spans phases (invite, info, recovery) on the stack beneath it;
 * buffers used by one phase are gone before the next one connects.
 * tools/verify_stack.py checks the resulting worst-case depth. */
#if UNTOOL_CERT_DIAG
static void AFTER_M80_TABLES enroll_show_diag(u8 phase,u8 code);
#else
static inline void enroll_show_diag(u8 phase,u8 code){ (void)phase; (void)code; }
#endif
static u8 __attribute__((noinline)) enroll_prepare(u8 pairing,char invite[25]){
	char b[48];
	u32 ca_size=0;
	UzenetCaResult ca;
	EspAtResult at;

    /* After an edit, show the server again to confirm it. */
    do{
        UiClear(); UI_PRINT(2,2,"UzeNet server");
        UiPrint(2,5,uzenet_host);
        UI_PRINT(2,8,"(A)[1] use  (B)[2] edit");
        UI_PRINT(2,10,"Server trust roots are bundled");
    }while((InputChooseAB()&BTN_B) && (edit_uzenet_host(),1));
	if(!UzenetConfigHostValid(uzenet_host)){
		UI_LOG_CLEAR("Enroll / Repair"); UI_LOG_ADD("Set server first"); UiLogWait(); return 0;
	}
	if(!pairing && !InputInviteCode(invite)) return 0;
    if(!enrollment_agreement()) return 0;
	UI_LOG_CLEAR("Enroll / Repair");
	if(pairing && !SerialDumpRamInit()){
		UI_LOG_ADD("No SPI RAM: use Invite or [5] SSL.CRT"); UiLogWait(); return 0;
	}
    UI_LOG_ADD("Checking trust roots");
	ca=UzenetCaValidateForHost(uzenet_host,UZENET_CA_PATH,&ca_size);
	if(ca!=UZCA_OK){
		UiLogAdd_P(UzenetCaResultText_P(ca));
		UI_LOG_ADD("Need UZCA.BIN on SD"); UiLogWait(); return 0;
	}
	sprintf_P(b,PSTR("Roots: %lu bytes"),(unsigned long)ca_size); UiLogAdd(b);

	if(!EspAtEnsureCommandMode()){
		UI_LOG_ADD("AT mode failed"); UiLogWait(); return 0;
	}
	if(!EspAtWifiConnected()){
		UI_LOG_ADD("No Wi-Fi IP: run WiFi setup"); UiLogWait(); return 0;
	}
	if(!EspCoprocLinkStatus(0,0)){
		UI_LOG_ADD("Need UzeNet FW: Install FW"); UiLogWait(); return 0;
	}
	(void)EspAtRun_P(PSTR("AT+CIPCLOSE"),90,&at);
	esp_sysflash_last_err=0;
	UiProgressBegin();
    enrollment_status(PSTR("Installing trust roots"));
	ca=UzenetCaInstall(UZENET_CA_PATH,(u16)ca_size,pki_progress);
    UiProgressEnd();
	if(ca!=UZCA_OK){ UiLogAdd_P(UzenetCaResultText_P(ca)); enroll_show_diag(1u,ca); UiLogWait(); return 0; }
	return 1;
}

/* B during a held pairing poll: set by pair_cancel, read by enroll_pair. */
static u8 pair_cancelled;
static u8 AFTER_M80_TABLES pair_cancel(void){ if(InputMenu()&BTN_B) pair_cancelled=1; return pair_cancelled; }
static u16 frames_now(void){ return VsyncTicks(); }

/* Guest (2) or phone/PC browser (1) pairing. Returns 0 if the user cancels. */
static u8 __attribute__((noinline)) AFTER_M80_TABLES enroll_pair(u8 pairing,UzenetEnrollInfo* info,UzenetEnrollResult* result){
    char token[44],code[9];
    UzenetEnrollResult er=UzenetPairRequest(uzenet_host,pairing==2?"GUEST":"START",info);
    crumb(1,er);
    uzenet_enroll_progress=0; UiProgressEnd();
    if(pairing==2){
        if(er==UZENROLL_PAIR_STARTED && info->cert_len==43 && !info->recovery_len){
            SpiRamReadInto(1,UzenetEnrollCertAddress(info),token,43); token[43]=0;
            er=UzenetPairRequest(uzenet_host,token,info);
        }else if(er==UZENROLL_PAIR_STARTED) er=UZENROLL_BAD_REPLY;

    }else if(er==UZENROLL_PAIR_STARTED && info->name_len==8 && info->recovery_len==0 && info->cert_len==280){
        u16 address=UzenetEnrollCertAddress(info);
        SpiRamReadInto(1,address,token,43); token[43]=0;
        UzenetEnrollReadName(info,code,sizeof(code));
        UiClear(); UiPairQr((u16)(address+108));
        UI_PRINT(48,2,"Scan to connect"); UI_PRINT(48,4,"or open:");
        /* The URL (up to 64 characters at +43) in lines of 24, read
         * straight from SPI RAM. */
        for(u8 i=0;i<3;i++){ char line[25]; SpiRamReadInto(1,(u16)(address+43+i*24),line,24); line[24]=0; UiPrint(48,(u8)(6+i),line); if(strlen(line)<24) break; }
        /* Spaced out: composite blur runs adjacent letters together. */
        char spaced[16];
        for(u8 i=0;i<8;i++){ spaced[2*i]=code[i]; spaced[2*i+1]=' '; }
        spaced[15]=0;
        UI_PRINT(48,10,"Match this TV code:"); UiPrint(48,12,spaced);
        UI_PRINT(48,15,"Expires in 10 minutes"); UI_PRINT(48,18,"(B)[2] cancel");
        /* The server accepts polls 5 s apart and may hold a pending poll
         * open until the browser approves (then the reply is immediate).
         * Start polls 8 s apart, counting the poll itself: a held poll has
         * used that time, so the next follows after 1 s. The server ends
         * the 10-minute window; 600 polls outlast it. */
        u16 took=480u; /* the first poll follows after 1 s */
        pair_cancelled=0;
        for(u16 attempt=0;attempt<600;attempt++){
            u16 wait=took>=420u?60u:480u-took;
            for(u16 frame=0;frame<wait;frame++){ if(InputMenu()&BTN_B) return 0; WaitVsync(1); }
            u16 start=frames_now();
            uzenet_enroll_cancel=pair_cancel;
            er=UzenetPairRequest(uzenet_host,token,info);
            uzenet_enroll_cancel=0;
            crumb(2,(u8)attempt);crumb(3,er);
            if(pair_cancelled) return 0;
            took=(u16)(frames_now()-start);
            if(er!=UZENROLL_PAIR_PENDING) break;
        }
        UI_LOG_CLEAR("Browser registration");
    }else if(er==UZENROLL_PAIR_STARTED) er=UZENROLL_BAD_REPLY;
    *result=er;
    return 1;
}

#if UNTOOL_CERT_DIAG
/* Capture ESP8266 SSL/WiFi/NTP/PKI state into SPI RAM (CERT_DIAG_BASE) and
 * log a compact diagnostic summary + hint on every enrollment failure screen.
 * Static struct + leaf union keeps AVR code & stack compact (verify_stack.py). */
static void __attribute__((noinline)) AFTER_M80_TABLES enroll_show_diag(u8 phase,u8 code){
    static CertDiagSnap s;
    union {
        EspCoprocSslInfo si;
        EspCoprocWifiInfo wi;
        EspCoprocPkiInfo pi;
        EspCoprocLinkTestRes lt;
    } u;
    char line[56];
    memset(&s,0,sizeof(s));
    s.phase=phase; s.code=code; s.sysflash_err=esp_sysflash_last_err; s.lt_stage=0xFFu;
    if(EspCoprocSslInfoGet(&u.si)){
        s.wifi_flags|=4u; s.ssl_stage=u.si.stage; s.ssl_result=u.si.result;
        s.esp_err=u.si.last_esp_err; s.sys_err=u.si.last_sys_err;
        s.tls_err=u.si.last_tls_err; s.cert_flags=u.si.last_cert_flags;
        s.heap_kb=(u16)(u.si.last_min_heap8>>10);
    }
    if(phase==4u && UzenetAssocLastLinkTest(&u.lt)){
        s.lt_stage=u.lt.stage;
        if(u.lt.tls_err) s.tls_err=u.lt.tls_err;
        if(u.lt.cert_flags) s.cert_flags=u.lt.cert_flags;
        s.heap_kb=(u16)(u.lt.min_heap>>10);
    }
    if(EspCoprocWifiInfoGet(&u.wi)){
        s.wifi_flags|=(u8)(8u|(u.wi.connected?1u:0u)|(u.wi.ntp_synced?2u:0u));
        s.rssi=u.wi.rssi;
    }
    for(u8 slot=0;slot<3u;slot++){
        if(EspCoprocPkiInfoGet(slot,&u.pi) && u.pi.valid_pem)
            s.wifi_flags|=(u8)(16u<<slot);
    }
    CertDiagSave(&s);
    u16 te=(u16)(s.tls_err<0?-s.tls_err:s.tls_err);
    sprintf_P(line,PSTR("D%u/%u S%u E%X T%c%X F%X W%02X"),
        s.phase,s.code,s.ssl_stage,(u16)s.esp_err,
        s.tls_err<0?'-':'+',te,(u16)s.cert_flags,s.wifi_flags);
    UiLogAdd(line);
    sprintf_P(line,PSTR("R%d H%uK SF%u LT%u"),
        (int)s.rssi,s.heap_kb,s.sysflash_err,s.lt_stage==0xFFu?9u:s.lt_stage);
    UiLogAdd(line);
    u8 hint=s.sysflash_err?1u:
        ((s.wifi_flags&10u)==8u)?2u:
        (s.cert_flags&0x0201)?3u:
        (s.cert_flags&0x0008)?4u:
        (s.tls_err==(s16)-0x7F00)?5u:
        ((s.wifi_flags&4u)&&(s.ssl_stage==1u||s.ssl_stage==2u))?6u:0u;
    if(hint){
        static const char hints[] PROGMEM=
            "PKI flash fail\0"
            "NTP unsynced\0"
            "Cert date/clock\0"
            "CA mismatch\0"
            "ESP low RAM\0"
            "DNS/port blocked";
        UiLogAdd_P(FlashText(hints,(unsigned)(hint-1u),5u));
    }
}
#endif

/* Returns 1 for Try again (offered when retry is set: browser or guest pairing). */
static u8 __attribute__((noinline)) AFTER_M80_TABLES enroll_failed(UzenetEnrollResult er,const UzenetEnrollInfo* info,u8 retry){
	char b[48];
    /* Error payloads carry the server's reason in the name field.
     * Keep disabled-guest and quota messages visible, and never interpret
     * credential/bootstrap payloads as an error explanation. */
    if(info->server_status && info->name_len && !info->cert_len && !info->recovery_len){
        for(u8 offset=0;offset<info->name_len;){
            u8 count=info->name_len-offset;
            if(count>=sizeof(b)) count=sizeof(b)-1;
            SpiRamReadInto(UZENET_ENROLL_STAGE_BANK,
                UZENET_ENROLL_STAGE_BASE+UZENET_ENROLL_HEADER_BYTES+offset,b,count);
            b[count]=0; UiLogAdd(b); offset+=count;
        }
    }else
        UiLogAdd_P(UzenetEnrollResultText_P(er));
#ifdef SPIRAM_PROBE_REPORT
    if(er==UZENROLL_NO_SPIRAM){
        extern u8 spiram_probe_failure[6];
        u8* f=spiram_probe_failure;
        sprintf_P(b,PSTR("RAM %02X:%04X %02X/%02X SPI %02X"),
            f[0],(u16)(f[1]|((u16)f[2]<<8)),f[3],f[4],f[5]);
        UiLogAdd(b);
    }
#endif
    enroll_show_diag(2u,(u8)er);
    if(!retry){ UiLogWait(); return 0; }
    UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Try again"); UI_PRINT(20,UI_FOOTER_Y,"(B)[2] Cancel");
    return !(InputChooseAB()&BTN_B);
}

static void AFTER_M80_TABLES enroll_verify_finish(const char *account, const char *recovery){
	char b[36];
	UI_LOG_ADD("Setup 5/5: Verify saved TLS link");
	UiProgressBegin();
	esp_apply_progress=saved_link_status;
	UzenetAssocResult verify=UzenetConfigureAndVerifySavedLink(uzenet_host);
	esp_apply_progress=0;
	crumb(9,verify);
	UiProgressEnd();
	if(verify!=UZASSOC_OK){
		UiLogAdd_P(UzenetAssocResultText_P(verify));
		if(UzenetAssocDiagText_P()) UiLogAdd_P(UzenetAssocDiagText_P());
		enroll_show_diag(4u,(u8)verify);
		UI_LOG_ADD("Credentials remain installed");
		UI_LOG_ADD("Reset " ESP_TARGET_NAME "; check MAIN SCREEN"); UiLogWait(); return;
	}
	g_cfg.at_baud=9600UL;
	crumb(10,0);

	UiClear();
	UI_PRINT(2,1,UNTOOL_TITLE);
	UI_PRINT(2,2,"Setup 5/5 verified - SETUP COMPLETE!");
	sprintf_P(b,PSTR("Account: %s"),account); UiPrint(2,5,b);
	if(recovery[0]){
		UI_PRINT(2,8,"Save recovery code:");
		UiPrint(2,10,recovery);
	}else{
		UI_PRINT(2,8,"Device ready");
		UI_PRINT(2,10,"Recovery kept");
	}
	UI_PRINT(2,13,"Device associated");
	UI_PRINT(2,14,"Saved TLS ready - SETUP COMPLETE!");
	UiLogWait();
}

/* Autonomous on-ESP enrollment: returns 1 if handled (success or server error), 0 if unsupported. */
static u8 AFTER_M80_TABLES enroll_on_esp(const char *invite, char recovery[33]){
	char req[40], msg[64];
	u8 st=0, pki_ok=0;
	strcpy_P(req,PSTR("UZENROLL2 ")); strcat(req,invite);
	recovery[0]=0; msg[0]=0;
	if(!EspCoprocEnroll(uzenet_host,req,&st,&pki_ok,msg,sizeof(msg),recovery,33)) return 0u;
	uzenet_enroll_progress=0; UiProgressEnd();
	if(st==0u && pki_ok){
		msg[13]=0;
		enroll_verify_finish(msg,recovery);
		return 1u;
	}
	UI_LOG_CLEAR("Enroll failed");
	if(msg[0]) UiLogAdd(msg);
	else UI_LOG_ADD("ESP TLS/PKI error");
	enroll_show_diag(5u,st);
	UiLogWait();
	return 1u;
}

static void AFTER_M80_TABLES enroll_install(u8 pairing,UzenetEnrollInfo* info,char recovery[33]){
	char account[14];
	char b[36];
	UzenetCertResult cr;
	UzenetCertImages images;

	UI_LOG_ADD("Enrollment received");
	UzenetEnrollReadName(info,account,sizeof(account));
	if(pairing<3) UzenetEnrollReadRecovery(info,recovery,33);
	cr=UzenetCertValidateSpi(UZENET_ENROLL_STAGE_BANK,UzenetEnrollCertAddress(info),info->cert_len,&images);
	crumb(5,cr);
	if(cr!=UZCERT_OK){ UI_LOG_ADD("Invalid credential"); enroll_show_diag(3u,(u8)cr); UiLogWait(); return; }
	sprintf_P(b,PSTR("Account %s"),account); UiLogAdd(b);

	/* Write complete ESP-AT v2.3 PKI images directly into the named partitions.
	 * The private key never touches the SD card or AVR SRAM as a whole. */
	esp_sysflash_last_err=0;
	UiProgressBegin();
	enrollment_status(PSTR("Installing credentials"));
	crumb(6,0);
	cr=UzenetCertInstallSpi(UZENET_ENROLL_STAGE_BANK,&images,pki_progress);
	UiProgressEnd();
	crumb(8,cr);
	if(cr!=UZCERT_OK){ UiLogAdd_P(UzenetCertResultText_P(cr)); enroll_show_diag(3u,(u8)cr); UiLogWait(); return; }
	enroll_verify_finish(account,recovery);
}

static void __attribute__((unused)) do_enroll_uzenet(u8 pairing){
    UzenetEnrollSetAgreement(0);
    if(pairing==1){
        UiClear(); UI_PRINT(2,1,UNTOOL_TITLE);
        UI_PRINT(2,2,"Setup 4/5: Register device");
        UI_PRINT(2,5,"(A)[1] Phone / PC");
        UI_PRINT(2,7,"(B)[2] GUEST (LIMITED ACCESS)");
        UI_PRINT(2,9,"(X)[3] Account tools");
        UI_PRINT(2,11,"(Y)[4] Cancel");
        UI_PRINT(2,13,"(Select)[5] Import SSL.CRT from SD");
        u16 choice;
        do { WaitVsync(1); choice=InputMenu(); } while(!(choice&(BTN_A|BTN_B|BTN_X|BTN_Y|BTN_SELECT)));
        if(choice&BTN_Y) return;
        if(choice&BTN_SELECT){
            while(InputPad()&BTN_SELECT)WaitVsync(1);
            EspToolLaunch(ESP_TOOL_SSL_IMPORT);return;
        }
        while(InputPad()&(BTN_A|BTN_B|BTN_X)) WaitVsync(1);
        pairing=(choice&BTN_X)?3:((choice&BTN_B)?2:1);
    }
#ifdef ESP_ENROLL_STANDALONE
    if(pairing==3){
        UiClear(); UI_PRINT(2,2,"UzeNet account");
        UI_PRINT(2,5,"(A)[1] Log in"); UI_PRINT(2,7,"(B)[2] Sign up with email");
        UI_PRINT(2,9,"(X)[3] Device status / repair");
        UI_PRINT(2,11,"(Y)[4] Cancel");
        u16 choice;
        do { WaitVsync(1); choice=InputMenu(); } while(!(choice&(BTN_A|BTN_B|BTN_X|BTN_Y)));
        if(choice&BTN_Y) return;
        pairing=(choice&BTN_X)?5:((choice&BTN_B)?4:3);
        while(InputPad()&(BTN_A|BTN_B|BTN_X)) WaitVsync(1);
    }
#endif
#ifdef ESP_ENROLL_STANDALONE
    if(pairing==5 && !AccountToolsMenu(uzenet_host)) return;
#endif
    /* Enrollment can leave a live transparent tunnel. Never poll it as AT. */
    esp_time_enabled=0; esp_time_utc[0]=0;
	char invite[25]="";
	char recovery[33];
	UzenetEnrollResult er;
	UzenetEnrollInfo info={0};

	if(!enroll_prepare(pairing,invite)) return;
again:
	for(u8 i=1;i<PAIR_CRUMBS;i++)crumb(i,0xff);
	crumb(0,0xA5);
	UiProgressBegin();
    uzenet_enroll_progress=enrollment_status;
    if(pairing>=3){
        UiProgressEnd();
        recovery[0]=0;
        u8 received=pairing==5?AccountTools(uzenet_host,&info,&er):account_enroll(pairing==4,&info,&er,recovery);
        uzenet_enroll_progress=0;
        if(!received) return;
        UI_LOG_CLEAR("UzeNet account");
    }else if(pairing){
        if(!enroll_pair(pairing,&info,&er)) return;
	}else {
		if(enroll_on_esp(invite,recovery)) return;
		uzenet_enroll_progress=0; UiProgressEnd();
		if(!SerialDumpRamInit()){
			UI_LOG_ADD("No SPI RAM: update UzeNet FW"); UiLogWait(); return;
		}
		UiProgressBegin();
		uzenet_enroll_progress=enrollment_status;
		er=UzenetEnrollDownload(uzenet_host,invite,&info);
		uzenet_enroll_progress=0; UiProgressEnd();
	}
	crumb(4,er);
	if(er!=UZENROLL_OK){ if(enroll_failed(er,&info,(u8)(pairing-1)<2)) goto again; return; }
	enroll_install(pairing,&info,recovery);
}

#endif

#ifdef ESP_WIFI_STANDALONE
static void __attribute__((noinline)) wifi_connection_error(void){
    DiagRecord(DIAG_START,4,esp_wifi_step,((u16)esp_wifi_error<<8)|esp_wifi_join_error);
    DiagRecord(DIAG_START,5,0,esp_wifi_rx);
    char detail[48];
    UI_LOG_ADD("E09 Failed step:");
    UiLogAdd_P(EspWifiStepName());
    sprintf_P(detail,PSTR("Result %u Join %u RX %u"),esp_wifi_error,esp_wifi_join_error,esp_wifi_rx);
    UiLogAdd(detail);
    UI_LOG_ADD("Result 1=ERROR 2=timeout 0=local");
    UI_LOG_ADD("Join: 1=time 2=password 3=AP 4=failed");
}

static u8 wifi_import_only;
static u8 __attribute__((noinline)) import_wifi_cfg(void){
    char ssid[33];
    u8 open=0;
    WifiCfgImportResult res=WifiCfgImportRead(ssid,0,&open);
    if(res!=WIFI_CFG_OK){
        UI_LOG_CLEAR("Import UZENET.CFG from SD");
        UiLogAdd_P(WifiCfgImportResultText(res));
        if(res==WIFI_CFG_NOT_FOUND || res==WIFI_CFG_EMPTY)
            UI_LOG_ADD("Format: line 1 SSID, line 2 password");
        UiLogWait();
        return 0;
    }
    UiClear(); UI_PRINT(2,1,UNTOOL_TITLE);
    UI_PRINT(2,3,"Import UZENET.CFG from SD");
    UI_PRINT(2,5,"SSID: "); UiPrint(8,5,ssid);
    UI_PRINT(2,7,"Security: ");
    UiPrint_P(12,7,open?PSTR("Open (no password)"):PSTR("Password set (hidden)"));
    UI_PRINT(2,9,"Source: /UZENET.CFG (UzeboxPC format)");
    UI_PRINT(2,11,"Connect and save WiFi settings to this " ESP_TARGET_NAME "?");
    UI_PRINT(2,13,"Remove UZENET.CFG from SD after setup.");
    UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Connect  (B)[2] Cancel");
    if(InputChooseAB()&BTN_B) return 0;
    res=WifiCfgImportRead(g_cfg.ssid,g_cfg.pass,&g_cfg.open_network);
    if(res!=WIFI_CFG_OK){
        UI_LOG_CLEAR("Import UZENET.CFG from SD");
        UiLogAdd_P(WifiCfgImportResultText(res));
        UiLogWait();
        return 0;
    }
    g_cfg.bssid[0]=0;
    return 1;
}

static void setup_wifi(void){
    EspUartReopen(g_cfg.at_baud);
    u16 choice;
    u8 manual,wifi_state,have_ssid;
    char saved_ssid[33];
    const u16 actions=BTN_A|BTN_B|BTN_X|BTN_Y|BTN_SELECT;
    const u16 end_actions=BTN_A|BTN_B|BTN_X|BTN_Y;
choose_network:
    if(!EspAtEnsureCommandMode()){
        UI_LOG_CLEAR("WiFi setup"); UI_LOG_ADD("E11 No AT mode"); UiLogWait(); return;
    }
    if(wifi_import_only){
        wifi_import_only=0;
        saved_ssid[0]=0;
        if(!import_wifi_cfg()) return;
        goto connect_wifi;
    }
    have_ssid=EspAtWifiSsid(saved_ssid,&wifi_state);
    UiClear(); UI_PRINT(2,1,UNTOOL_TITLE);
    UI_PRINT(2,2,"Setup 3/5: Connect to WiFi");
    UI_PRINT(2,5,"Select 2.4 GHz WiFi");
    UI_PRINT(2,7,"(A)[1] Scan  (X)[3] Manual  (Select)[5] Import UZENET.CFG");
    UI_PRINT(2,9,"Target SSID:");
    if(g_cfg.ssid[0])UiPrint(16,9,g_cfg.ssid);
    else if(have_ssid&&saved_ssid[0])UiPrint(16,9,saved_ssid);
    else UI_PRINT(16,9,"not selected");
    if(!have_ssid)UI_PRINT(2,10,ESP_TARGET_NAME " SSID/state query unavailable");
    static const char wifi_states[] PROGMEM="Not started\0Connected; waiting for DHCP\0Connected / IPv4 ready\0Connecting\0Disconnected\0State unavailable";
    UiPrint_P(2,11,FlashText(wifi_states,wifi_state,5));
    UI_PRINT(2,13,"Reconnect uses saved WiFi; certificate is kept");
    UI_PRINT(2,UI_FOOTER_Y,"(Y)[4] Reconnect saved WiFi  (B)[2] Tools");
    while(InputPad()&actions)WaitVsync(1);
    do{WaitVsync(1);choice=InputMenu();}while(!(choice&actions));
    while(InputPad()&actions)WaitVsync(1);
    if(choice&BTN_B)return;
    if(choice&BTN_Y){
        UI_LOG_CLEAR("Reconnect saved WiFi");
        if(have_ssid)UiLogAdd(saved_ssid);
        UiProgressBegin();esp_apply_progress=enrollment_status;
        u8 reconnected=EspReconnectSavedWifi();
        esp_apply_progress=0;UiProgressEnd();
        if(!reconnected){
            if(esp_wifi_join_error==2)UI_LOG_ADD("Saved password rejected: use Scan / Manual");
            else if(esp_wifi_join_error==3)UI_LOG_ADD("Saved AP not found: retry or use Scan");
            else if(esp_wifi_error==2)UI_LOG_ADD("Reconnect timed out: retry or use Scan");
            else UI_LOG_ADD("Saved reconnect failed: retry or use Scan / Manual");
            UI_LOG_ADD("Certificate unchanged");UiLogWait();goto choose_network;
        }
    }else if(choice&BTN_SELECT){
        if(!import_wifi_cfg()) goto choose_network;
        goto connect_wifi;
    }else{
        manual=(choice&BTN_X)!=0;
select_network:
        if(manual){
            if(!InputText(g_cfg.ssid,sizeof(g_cfg.ssid),0)) goto choose_network;
            g_cfg.bssid[0]=0; g_cfg.open_network=0;
        }else if(!do_wifi_scan()) goto choose_network;
        g_cfg.pass[0]=0;
        if(!g_cfg.open_network && !InputWifiPassword(g_cfg.pass,sizeof(g_cfg.pass),g_cfg.ssid)) goto select_network;
        if(manual) g_cfg.open_network=!g_cfg.pass[0];
connect_wifi:
        EspCfgChanged(1);
        g_cfg.wifi_mode=1; g_cfg.dhcp_sta=1; g_cfg.autoconn=1;
        g_cfg.cipmux=1; g_cfg.transparent=0; g_cfg.server_enable=0;
        UI_LOG_CLEAR("Connecting WiFi...");
        UiProgressBegin();esp_apply_progress=enrollment_status;
        u8 connected=EspConnectWifi();
        esp_apply_progress=0;UiProgressEnd();
        if(!connected){
            UI_LOG_CLEAR("WiFi connection failed");
            UiLogAdd(g_cfg.ssid);
            wifi_connection_error();
            UiLogWait(); goto choose_network;
        }
    }
    UI_LOG_CLEAR("Checking WiFi");
    u8 ready=wait_startup_wifi();
    if(ready==2)goto choose_network;
    if(!ready){
        UI_LOG_ADD("E10 No WiFi IP address");
        UI_LOG_ADD("Retry WiFi setup"); UiLogWait(); goto choose_network;
    }
    UiClear(); UI_PRINT(2,2,"Setup 3/5 complete - WiFi connected");
    UI_PRINT(4,4,"SSID: ");UiPrint(10,4,g_cfg.ssid[0]?g_cfg.ssid:saved_ssid);
    UI_PRINT(4,5,"IPv4: ");UiPrint(10,5,esp_wifi_ip);
    UI_PRINT(4,6,"MAC: ");UiPrint(10,6,esp_wifi_mac);
    if(!EspAtFirmwareCurrent()){
        UI_PRINT(4,8,"Install UzeNet firmware before Radio / registration");
        UiLogWait();goto choose_network;
    }
    u8 bl6_ok=EspAtReadBl6Prefs();
    u8 bl6_msg=0;
    for(;;){
        UiClearRow(11);UiClearRow(12);UiClearRow(13);
        UI_PRINT(4,8,"Next 4/5: Certificate setup (or check existing saved SSL link)");
        UI_PRINT(4,9,"UzeNet server: ");UiPrint(19,9,uzenet_host);
        UI_PRINT(4,11,"Bootloader presence: ");
        UiPrint_P(25,11,!bl6_ok?PSTR("SHOW (update FW to change)")
                  :(esp_bl6_presence?PSTR("SHOW (default)")
                                    :PSTR("HIDE (private)")));
        UI_PRINT(4,12,"(X)[3] Toggle Bootloader presence (SHOW/HIDE)");
        if(bl6_msg)UiPrint_P(4,13,bl6_msg==1?PSTR("Saved."):PSTR("Update UzeNet FW for BL6 privacy"));
        UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Check saved SSL  (Y)[4] Cert setup  (X)[3] Privacy  (B)[2] Tools");
        while(InputPad()&end_actions)WaitVsync(1);
        do{WaitVsync(1);choice=InputMenu();}while(!(choice&end_actions));
        while(InputPad()&end_actions)WaitVsync(1);
        if(choice&BTN_X){
            u8 next=esp_bl6_presence==0?1:0;
            if(EspAtSetPresence(next)){bl6_ok=1;bl6_msg=1;}
            else bl6_msg=2;
            continue;
        }
        if(choice&BTN_A)EspToolLaunch(ESP_TOOL_HOME);
        else if(choice&BTN_Y)do_enroll_uzenet(1);
        break;
    }
}

#endif

#if !defined(ESP_ENROLL_STANDALONE) && !defined(ESP_CONSOLE_STANDALONE) && !defined(ESP_WIFI_STANDALONE)
static void __attribute__((noinline)) do_bl6_privacy(void){
    esp_time_enabled=0; esp_time_utc[0]=0;
    UiClear(); UI_PRINT(2,1,UNTOOL_TITLE);
    UI_PRINT(2,2,"Bootloader 6 Privacy & Shell");
    if(!EspAtEnsureCommandMode()){
        UI_PRINT(2,5,"E11 No AT mode");
        UiLogWait(); return;
    }
    u8 bl6_ok=EspAtReadBl6Prefs();
    u8 status=0;
    const u16 actions=BTN_A|BTN_B|BTN_X;
    for(;;){
        UiClearRow(5);UiClearRow(7);UiClearRow(15);
        UI_PRINT(2,5,"Online presence: ");
        UiPrint_P(19,5,!bl6_ok?PSTR("SHOW (update UzeNet FW)")
                  :(esp_bl6_presence?PSTR("SHOW (default ON)")
                                    :PSTR("HIDE (private)")));
        UI_PRINT(2,7,"Boot shell:      ");
        UiPrint_P(19,7,esp_bl6_shell==1?PSTR("UNOS.UZE (sticky)")
                  :PSTR("BL6 Menu (default)"));
        UI_PRINT(2,10,"(A)[1] Toggle presence (SHOW / HIDE)");
        UI_PRINT(2,12,"(X)[3] Toggle Boot Shell (BL6 / UNOS.UZE)");
        if(status)UiPrint_P(2,15,status==1?PSTR("Saved to ESP8266 NVS.")
                            :PSTR("AT error - update UzeNet FW first."));
        UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Presence  (X)[3] Boot Shell  (B)[2] Back");
        while(InputPad()&actions)WaitVsync(1);
        u16 c;
        do{WaitVsync(1);c=InputMenu();}while(!(c&actions));
        while(InputPad()&actions)WaitVsync(1);
        if(c&BTN_B)return;
        if(c&BTN_A){
            u8 next=esp_bl6_presence==0?1:0;
            if(EspAtSetPresence(next)){bl6_ok=1;status=1;}else status=2;
        }else if(c&BTN_X){
            u8 next=esp_bl6_shell==1?0:1;
            if(EspAtSetBootShell(next))status=1;else status=2;
        }
    }
}
#endif

static u16 startup_tick,stage_tick,last_tick;
static u8 update_offered,tool_update_avail;
/* 1 when the ESP runs an older official UzeNet release than the one bundled
 * in UN_TOOL.UZE (listed in its extras sector). Unknown builds return 0. */
static u8 __attribute__((noinline)) firmware_older(u32 build){
    u8 b[EX_OLD];
    if(!build || !EspSdOpen(ESP_FW_UZE_PATH) || !EspSdSeek(ESP_EXTRAS_OFFSET) ||
       EspSdRead(b,EX_OLD)!=EX_OLD || memcmp_P(b,PSTR("UZXTRA01"),8) ||
       build==ExU32(b+EX_FW2M_BUILD) || build==ExU32(b+EX_FW1M_BUILD))return 0;
    for(u8 i=0;i<b[EX_OLD_COUNT] && i<EX_OLD_MAX;i++){
        u32 old;
        if(EspSdRead(&old,4)!=4)return 0;
        if(old==build)return 1;
    }
    if(EspSdSeek(ESP_EXTRAS_OFFSET+ESP_EXTRAS_BYTES) &&
       EspSdRead(b,8)==8 && !memcmp_P(b,PSTR("UZXTRA02"),8) &&
       EspSdSeek(ESP_EXTRAS_OFFSET+ESP_EXTRAS_BYTES+EX2_OLD_COUNT) &&
       EspSdRead(b,4)==4 && b[0]<=EX2_OLD_MAX){
        for(u8 i=0;i<b[0];i++){
            u32 old;
            if(EspSdRead(&old,4)!=4)return 0;
            if(old==build)return 1;
        }
    }
    return 0;
}
static void dump_status(void){
    UiClearRow(19);
#if UNTOOL_SERIAL_DUMP || defined(UNTOOL_SERIAL_DUMP_TEST)
    UiPrint_P(2,19,SerialDumpEnabled()?PSTR("Select / [5] SD Serial Dump: ON"):SerialDumpError()?PSTR("Select / [5] SD Serial Dump: ERROR (stopped)"):PSTR("Select / [5] SD Serial Dump: OFF"));
#elif UNTOOL_LAN_DEBUG
    char st[28],line[56];
    LanDebugFormatStatus(st,sizeof(st));
    snprintf_P(line,sizeof(line),PSTR("Select / [5] LAN Debug: %s"),st);
    UiPrint(2,19,line);
#endif
}
static u8 startup_stage;
static u16 startup_ticks(void){return VsyncTicks();}
static void __attribute__((noinline)) live_mode(void){
    UiClearRow(14);
    UiPrint_P(2,14,EspModeGet()==ESP_MODE_TUNNEL?PSTR("Live: server proof; IP is last AT snapshot"):EspModeGet()==ESP_MODE_AT?PSTR("Live: WiFi / IP and saved SSL checks"):PSTR("Live checks paused: transport unknown"));
}
static void startup_progress(PGM_P unused){
    (void)unused;u16 now=startup_ticks();if((u16)(now-last_tick)<15)return;last_tick=now;
    static const char names[] PROGMEM="Automatic tunnel reply\0Restore AT mode\0Check SSL socket\0Resume passthrough\0Server reply\0Saved SSL verified\0WiFi / IP address";
    /* This callback runs below an active AT parser. Keep one small timer
     * buffer and draw the stage directly from flash instead of copying it. */
    char text[32];
    UiClearRow(14);UiPrint_P(2,14,FlashText(names,startup_stage,6));
    snprintf_P(text,sizeof(text),PSTR("%c %us (total %us)"),"|/-\\"[(now/15)&3],(u16)(now-stage_tick)/60,(u16)(now-startup_tick)/60);
    UiPrint(31,14,text);
}
static void startup_ssl_stage(u8 stage,u8 attempt){
    if(stage!=startup_stage)stage_tick=startup_ticks();
    startup_stage=stage;
    DiagRecord(DIAG_SSL,stage,attempt,0);last_tick=startup_ticks()-15;startup_progress(0);
}

/* Use alignment padding before the video tables for startup polling. */
static u8 __attribute__((noinline,section(".text"))) wait_startup_wifi(void){
    for(u8 attempt=0;attempt<20;attempt++){
        if(EspAtWifiConnected()){DiagRecord(DIAG_START,1,1,esp_wifi_families);return 1;}
        if(InputPad()&BTN_B)return 2;
        WaitVsync(30);
    }
    return 0;
}

/* Frames from the startup reset to each step: 0 AT answered, 1 WiFi had
 * an IP, 2 the saved link answered or failed. Device summary shows them. */
static u16 boot_tick;
static void __attribute__((noinline)) mark_step(u8 step){DiagRecord(DIAG_START,13,step,(u16)(startup_ticks()-boot_tick));}

static void __attribute__((noinline)) setup_start(void){
restart:
    boot_tick=startup_ticks();
    if(HelpStateEnabled()){
        esp_time_enabled=0;
        EspHwResetNormal();EspUartReopen(9600UL);
        EspToolLaunch(ESP_TOOL_HELP);return;
    }
    u32 baud=9600UL;
    u8 at_ok;
    char diagnostic[48];
    /* A fresh start/Home owns the ESP. Helper returns skip setup_start(),
     * preserving their deliberate UART/session handoff instead. */
    esp_time_enabled=0; esp_time_utc[0]=0;
    DiagRecord(DIAG_START,0,0,0);
    UiClear(); UI_PRINT(2,1,UNTOOL_TITLE); UI_PRINT(2,2,"Resetting " ESP_TARGET_NAME " for startup checks");
    EspBootloaderStatus(diagnostic,sizeof(diagnostic));UiPrint(2,10,diagnostic);
#if UNTOOL_LAN_DEBUG
    if(!LanDebugActive()){EspUartReopen(baud);(void)LanDebugSyncStartup();}
#endif
    EspHwResetNormal();
    EspUartResetRxCount();
    UiClear(); UI_PRINT(2,1,UNTOOL_TITLE); UI_PRINT(2,2,"Checking firmware");
    EspUartReopen(baud);
    at_ok=EspAtEnsureCommandMode();
    if(at_ok){if(EspAtFirmwareCurrent())goto current;goto other_firmware;}
    if(probe_with_screen(&baud)){
        g_cfg.at_baud=baud;
        at_ok=1;
        if(EspAtFirmwareCurrent()) goto current;
    }else if(EspProbeWasCancelled()) return;
other_firmware:
    UiClear();
    UI_PRINT(2,1,UNTOOL_TITLE);
    RamStatus(20);
    dump_status();
    UI_PRINT(4,3,"Setup 1/5: Identify " ESP_TARGET_NAME " firmware");
    UiPrint_P(4,2,at_ok?PSTR(ESP_TARGET_NAME " AT firmware detected"):PSTR("No working AT firmware detected"));
    sprintf_P(diagnostic,PSTR("RX bytes: %lu"),(unsigned long)EspUartRxCount());
    UiPrint(2,5,diagnostic);
    if(at_ok){
        if(EspAtReadVersion())UiPrint(4,6,esp_at_version);
        else UI_PRINT(4,6,"AT version not reported");
        UI_PRINT(4,7,"UzeNet TLS firmware not detected");
        sprintf_P(diagnostic,PSTR("AT baud: %lu"),(unsigned long)baud);
        UiPrint(4,8,diagnostic);
        UI_PRINT(4,12,"Stock WiFi tools remain available via Tools");
        UiPrint_P(4,15,EspAtWifiConnected()?PSTR("WiFi: connected"):PSTR("WiFi: no station IP yet"));
        UI_PRINT(4,16,"IPv4: ");UiPrint(10,16,esp_wifi_ip);
        UI_PRINT(4,17,"MAC: ");UiPrint(10,17,esp_wifi_mac);
    }else if(EspUartRxCount()){
        UI_PRINT(2,7,"RX data; no AT/OK");
        UI_PRINT(2,8,"Check firmware/mode/baud");
    }else{
        UI_PRINT(2,7,"No RX bytes");
        UI_PRINT(2,8,"Check power/wiring/boot");
    }
    EspBootloaderStatus(diagnostic,sizeof(diagnostic));UiPrint(2,10,diagnostic);
    UI_PRINT(2,11,ESP_TARGET_NAME " ROM recovery supported");
    UI_PRINT(4,13,"Bundled " ESP_TARGET_NAME " firmware is included in UN_TOOL.UZE");
    UI_PRINT(4,14,"Install first; no network required");
    UI_PRINT(4,UI_FOOTER_Y,"(A)[1] Install UzeNet firmware  (B)[2] Tools / WiFi");
    u16 stock_choice=InputChooseABSelect();
    if(stock_choice&BTN_SELECT){
#if UNTOOL_SERIAL_DUMP || defined(UNTOOL_SERIAL_DUMP_TEST)
        esp_time_enabled=0;EspToolLaunch(ESP_TOOL_DUMP);return;
#elif UNTOOL_LAN_DEBUG
        (void)LanDebugToggle();dump_status();return;
#endif
    }
    if((stock_choice&BTN_A) && do_flash_only()) setup_wifi();
    return;
current:
    mark_step(0);
    g_cfg.at_baud=baud;
    UiClear(); UI_PRINT(2,1,UNTOOL_TITLE); UI_PRINT(2,2,"Firmware compatible");
    RamStatus(20);
    dump_status();
    /* Local identity must stay visible while device/network checks wait. */
    sprintf_P(diagnostic,PSTR("Tool build: %lu"),(unsigned long)ToolInstalledBuild());UiPrint(2,6,diagnostic);
    EspBootloaderStatus(diagnostic,sizeof(diagnostic));UiPrint(2,10,diagnostic);
    u32 build=EspFirmwareBuild();
    DiagRecord(DIAG_START,2,0,(u16)build);DiagRecord(DIAG_START,3,0,(u16)(build>>16));
#if UNTOOL_LAN_DEBUG
    LanDebugRestore();
    dump_status();
#endif
    if(build){sprintf_P(diagnostic,PSTR("Firmware ID: %08lx"),(unsigned long)build);UiPrint(2,7,diagnostic);}
    else UI_PRINT(2,7,"Firmware ID: unavailable");
    /* Offered once per UN_TOOL session; Later keeps the current firmware. */
    if(!update_offered && firmware_older(build)){
        update_offered=1;
        UiClear(); UI_PRINT(2,1,UNTOOL_TITLE);
        UI_PRINT(2,3,"UzeNet firmware update available");
        sprintf_P(diagnostic,PSTR(ESP_TARGET_NAME " has older UzeNet firmware %08lx"),(unsigned long)build);UiPrint(2,5,diagnostic);
        UI_PRINT(2,6,"This UN_TOOL includes the current UzeNet firmware");
        UI_PRINT(2,8,"Update keeps your WiFi settings and certificate");
        UI_PRINT(2,9,"About 2 minutes; no network needed");
        UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Update now  (B)[2] Later");
        if(!(InputChooseAB()&BTN_B)){esp_time_enabled=0;EspToolLaunch(ESP_TOOL_APP_UPDATE);return;}
        goto current;
    }
    UI_PRINT(2,3,"UzeNet link: checking...");
    UI_PRINT(2,8,"Checking next setup step...");
    u8 probe=0,wifi_ready=0,no_link=0,saved=1;
    u8 live_check=0,misses=0;
    ConnectionClock clock={startup_ticks(),0,0,0,0};
    u16 poll_tick,draw_tick;
    UI_PRINT(2,4,"WiFi: connecting...");
refresh:
    probe=0;
    startup_tick=stage_tick=startup_ticks();last_tick=startup_tick-15;startup_stage=6;
    esp_apply_progress=startup_progress;
    wifi_ready=live_check?EspAtWifiConnected():wait_startup_wifi();
    ConnectionClockChecked(&clock,1,startup_ticks());
    if(!live_check)mark_step(1);
    esp_apply_progress=0;
    if(wifi_ready==2)return;
    UiClearRow(9);UiClearRow(13);
    if(wifi_ready){
        UI_PRINT(2,4,"IPv4:                  ");
        if(esp_wifi_ip[0])UiPrint(8,4,esp_wifi_ip);else UI_PRINT(8,4,"none");
        UI_PRINT(2,9,"IPv6: ");
        if(esp_wifi_ip6[0])UiPrint(8,9,esp_wifi_ip6);else UI_PRINT(8,9,"none");
        UI_PRINT(4,13,"MAC: ");UiPrint(10,13,esp_wifi_mac);
        startup_tick=stage_tick=startup_ticks();last_tick=startup_tick-15;startup_stage=UZSSL_STATUS;
        uzenet_ssl_progress=startup_ssl_stage;esp_apply_progress=startup_progress;
        probe=UzenetResumeBootSsl();
        /* SAVETRANSLINK boots in passthrough and leaves CIPMODE 1 after the
         * escape. CIPMODE 0 with no socket: nothing will reconnect, so the
         * reset and its long reply wait cannot help. Unclear: retry. */
        EspAtResult mode;
        saved=probe==1 || uzenet_ssl_failure!=UZSSL_NO_SOCKET ||
            !EspAtRun_P(PSTR("AT+CIPMODE?"),120,&mode) || mode.trans_mode!='0';
        if(probe!=1 && !live_check && saved){
            /* If the original socket was not ready, keep the cold proof path. */
            UI_PRINT(2,5,"Retrying saved SSL from reset...");
            EspHwResetNormal();
            EspUartReopen(9600UL);
            g_cfg.at_baud=9600UL;
            probe=UzenetCheckSslAutoconnect();
        }
#if UNTOOL_LAN_DEBUG
        if(LanDebugActive() && !radio_return && EspAtEnsureCommandMode()){
            LanDebugRestore();
            dump_status();
        }
#endif
        esp_apply_progress=0;uzenet_ssl_progress=0;
        ConnectionClockChecked(&clock,2,startup_ticks());
        DiagRecord(DIAG_RESULT,probe,uzenet_ssl_failure,(u16)(startup_ticks()-startup_tick));
        if(!live_check)mark_step(2);
        if(probe==1 && !tool_update_avail && UzenetCheckToolBuild()>ToolInstalledBuild())
            tool_update_avail=1;
    }else{
        UI_PRINT(2,4,"WiFi: no IP yet       ");
        if(EspModeGet()!=ESP_MODE_AT){probe=2;uzenet_ssl_failure=UZSSL_AT_UNAVAILABLE;}
    }
render_status:
    /* No saved socket even after the cold-reset retry: the ESP has no UzeNet
     * link to resume, so the next setup step is certificate setup, not a
     * retry. A socket that exists but does not answer is retried first. */
    no_link=wifi_ready && !probe && uzenet_ssl_failure==UZSSL_NO_SOCKET;
    UiClearRow(3);UiClearRow(8);UiClearRow(14);UiClearRow(16);UiClearRow(17);
    UiClearRow(5);
    UiPrint_P(2,5,tool_update_avail?PSTR("(X)[3] UPDATE AVAILABLE (UN_TOOL+FW)"):PSTR("(X)[3] Check for tool update"));
    if(!wifi_ready)UI_PRINT(30,5," (Connect WiFi first)");
    /* One line: the saved link's state, and why when it is not ready. */
    UI_PRINT(2,3,"UzeNet link: ");
    if(probe==2) UI_PRINT(15,3,"unknown - " ESP_TARGET_NAME " AT mode unavailable");
    else if(!wifi_ready) UI_PRINT(15,3,"waiting for WiFi");
    else if(probe==1) UI_PRINT(15,3,"active - server responding");
    /* CIPMODE 1: a link is saved but did not reconnect; say why instead. */
    else if(no_link && !saved) UI_PRINT(15,3,"none saved on this " ESP_TARGET_NAME);
    else{ UI_PRINT(15,3,"not ready - "); UiPrint_P(27,3,UzenetSslFailureText()); }
    if(probe==1){
        if(radio_return)UI_PRINT(2,8,"(A)[1] Back to UzeNet Radio  (B)[2] Tools");
        else UI_PRINT(2,8,"(A)[1] WiFi settings  (B)[2] Tools");
        UI_PRINT(2,16,"Setup 5/5 verified - SETUP COMPLETE!");
    }else if(probe==2){
        UI_PRINT(2,8,"(A)[1] Diagnose SSL  (B)[2] Tools");
        UiPrint_P(2,16,wifi_ready?PSTR("Setup 4/5 paused: Restore " ESP_TARGET_NAME " communication"):PSTR("Setup 3/5 paused: Restore " ESP_TARGET_NAME " communication"));
    }else if(no_link){
        UI_PRINT(2,8,"(A)[1] Set up certificate  (B)[2] Tools");
        UI_PRINT(2,16,"Setup 4/5: (A)[1] Set up certificate  (Y)[4] Restore saved link");
    }else if(wifi_ready){
        UI_PRINT(2,8,"(A)[1] Retry saved SSL  (B)[2] Tools");
        UI_PRINT(2,16,"Setup 4/5: (A)[1] Retry saved SSL link  (Y)[4] Set up certificate");
    }else{
        UI_PRINT(2,8,"(A)[1] Set up WiFi  (B)[2] Tools");
        UI_PRINT(2,16,"Setup 3/5: (A)[1] Connect to your 2.4 GHz WiFi");
    }
    /* A successful Home check leaves the raw tunnel ready for the next ROM.
     * Never inject idle AT clock requests into that stream. */
    if(probe || !wifi_ready || EspModeGet()!=ESP_MODE_AT)esp_time_enabled=0;
    else if(!esp_time_enabled)esp_time_enabled=1;
    live_mode();
    if(radio_step){
        /* The Radio's own diagnosis agrees: go straight to that step. */
        u8 step=radio_step-1;radio_step=0;
        if(step==UZ_BOOT_REASON_NO_LINK && no_link){do_enroll_uzenet(1);return;}
        if(step==UZ_BOOT_REASON_NO_WIFI && !wifi_ready && probe!=2){setup_wifi();return;}
    }
    u16 actions=BTN_A|BTN_B|BTN_X|BTN_SELECT;
    if(probe==2 || (wifi_ready && probe!=1)){
        actions|=BTN_Y;
        /* No saved link: if this module was paired before, its certificate
         * is still installed and Repair restores the link without pairing. */
        UiPrint_P(2,17,no_link?PSTR("(Y)[4] Restore saved link - keeps certificate"):probe==2?PSTR("(Y)[4] Retry saved SSL - keeps credentials"):PSTR("(Y)[4] Certificate setup: guest / account / SD"));
    }
    while(InputPad()&actions) WaitVsync(1);
    poll_tick=startup_ticks();draw_tick=poll_tick-60;
    u16 choice;
    while(!((choice=InputMenu())&actions)){
        u16 now=startup_ticks();ConnectionClockAdvance(&clock,now);
        if((u16)(now-draw_tick)>=60){
            UiClearRow(18);
            if(clock.valid&2)snprintf_P(diagnostic,sizeof(diagnostic),PSTR("WiFi checked %us ago; SSL checked %us ago"),clock.wifi,clock.ssl);
            else snprintf_P(diagnostic,sizeof(diagnostic),PSTR("WiFi checked %us ago; SSL not checked"),clock.wifi);
            UiPrint(2,18,diagnostic);draw_tick=now;live_mode();
            dump_status();
        }
        if((u16)(now-poll_tick)>=300){
            poll_tick=now;
            if(EspModeGet()==ESP_MODE_TUNNEL && wifi_ready){
                u8 ready=UzenetPollSavedLink();
                ConnectionClockChecked(&clock,2,startup_ticks());
                if(ready){misses=0;if(probe!=1){probe=1;goto render_status;}}
                else if(misses<2 && ++misses==2){probe=0;goto render_status;}
            }else if(EspModeGet()==ESP_MODE_AT){live_check=1;goto refresh;}
        }
        EspTimeIdle();
        show_time();
        WaitVsync(1);
    }
    while(InputPad()&actions) WaitVsync(1);
    if(choice&BTN_SELECT){
#if UNTOOL_SERIAL_DUMP || defined(UNTOOL_SERIAL_DUMP_TEST)
        esp_time_enabled=0;EspToolLaunch(ESP_TOOL_DUMP);return;
#elif UNTOOL_LAN_DEBUG
        (void)LanDebugToggle();dump_status();return;
#endif
    }
    /* Keep the proven tunnel: the Radio pings it before resetting the ESP. */
    if((choice&BTN_A) && probe==1 && radio_return){RadioReturnLaunch();return;}
    if(probe==1 && !(choice&BTN_X)){
        if(EspAtEnsureCommandMode()) esp_time_enabled=1;
    }
    if(choice&BTN_A){
        if(probe==2) EspToolLaunch(ESP_TOOL_DIAG);
        else if(no_link) do_enroll_uzenet(1);
        else if(wifi_ready && probe!=1) goto restart;
        else setup_wifi();
    }
    else if(choice&BTN_Y){
        if(no_link){esp_time_enabled=0;EspToolLaunch(ESP_TOOL_REPAIR);return;}
        if(probe==2) goto restart;
        do_enroll_uzenet(1);
    }
    else if(choice&BTN_X){
        if(!wifi_ready){
            if(probe==2)EspToolLaunch(ESP_TOOL_DIAG);
            else setup_wifi();
        }else{esp_time_enabled=0;EspToolLaunch(ESP_TOOL_UPDATE);}
    }
}

#ifdef ESP_ENROLL_STANDALONE
int main(void){
    EspUartInit();EspHwInit();u8 action=EspToolResume();
    if(!action)EspCfgDefaults();
    DiagInit(0);EspUartReopen(g_cfg.at_baud);
    VideoSyncSetRendering(20,SCREEN_TILES_V*8);
    if(!UzenetConfigLoadHost(uzenet_host))strcpy_P(uzenet_host,PSTR("uzenet.us"));
    do_enroll_uzenet(action==ESP_TOOL_ACCOUNT?3:(action==ESP_TOOL_REGISTER?1:0));
    /* Sent by the Radio: the start screen verifies and offers the way back. */
    for(;;)EspToolLaunch(RadioReturnReason()?ESP_TOOL_HOME:ESP_TOOL_RETURN);
}
#elif defined ESP_CONSOLE_STANDALONE
/* Keep startup code before Mode 80 tables to use alignment padding. */
int __attribute__((section(".text"))) main(void){
    EspUartInit(); EspHwInit();
    u8 action=EspToolResume();
    if(!action) EspCfgDefaults();
    EspUartReopen(g_cfg.at_baud);
    if(action==ESP_TOOL_UPDATE || !action || UpdatePending()) UpdateRun(action!=ESP_TOOL_UPDATE);
    else EspToolLaunch(ESP_TOOL_CONSOLE);
    for(;;) EspToolLaunch(ESP_TOOL_RETURN);
}
#elif defined ESP_WIFI_STANDALONE
int __attribute__((section(".text"))) main(void){
    EspUartInit();EspHwInit();
    u8 action=EspToolResume();if(!action)EspCfgDefaults();
    DiagInit(0);
    EspUartReopen(g_cfg.at_baud);
    VideoSyncSetRendering(20,SCREEN_TILES_V*8);
    if(!UzenetConfigLoadHost(uzenet_host))strcpy_P(uzenet_host,PSTR("uzenet.us"));
    if(action==ESP_TOOL_PING)do_ping();
    else if(action==ESP_TOOL_APPLY)do_apply();
    else{
        wifi_import_only=(action==ESP_TOOL_WIFI_IMPORT);
        setup_wifi();
    }
    for(;;)EspToolLaunch(RadioReturnReason()?ESP_TOOL_HOME:ESP_TOOL_RETURN);
}
#else
/* Keep startup code before Mode 80 tables to use alignment padding. */
int __attribute__((section(".text"))) main(void){
	EspUartInit();
	EspHwInit();
	EspSpiDeselect();
	if(!EspSdMount()){
		UI_PRINT(2,2,"SD mount failed");
		UI_PRINT(2,4,"Using defaults");
		WaitVsync(120);
	}
	u8 resumed=EspToolResume();
    radio_return=RadioReturnReason();
    /* Started by the Radio: open the setup step it found missing, once. */
    if(!resumed)radio_step=radio_return;
    if(!resumed) EspCfgDefaults();
    if(!resumed)HelpStateNewBoot();
    DiagInit(!resumed);
	if(!UzenetConfigLoadHost(uzenet_host))
		strcpy_P(uzenet_host,PSTR("uzenet.us"));
    if(HelpStateEnabled()&&(!resumed||!HelpStateTakeToolsReturn())){
        /* A real AVR restart may follow a ROM using a different UART baud. */
        if(!resumed){EspHwResetNormal();EspUartReopen(9600UL);}
        EspToolLaunch(ESP_TOOL_HELP);
    }
	if(resumed!=ESP_TOOL_RETURN) setup_start();
	u8 menu_dirty=1;
	while(1){
		EspTimeIdle();
		if(menu_dirty){draw_main_menu();menu_dirty=0;}
		show_time();
		u16 j=InputMenu();
		if(j&(BTN_UP|BTN_DOWN)){
			u8* sel=menu_cat?&menu_sel:&cat_sel;
			u8 max=menu_count()-1;
			if((j&BTN_UP) && *sel) (*sel)--;
			else if((j&BTN_DOWN) && *sel<max) (*sel)++;
			draw_menu_rows(0);
			while(InputHeld()&(BTN_UP|BTN_DOWN)) WaitVsync(1);
		}
        if(j&BTN_B){
            while(InputPad()&BTN_B) WaitVsync(1);
            if(menu_cat) menu_cat=0;
            else setup_start();
            menu_dirty=1;
        }
		if(j&BTN_A){
			menu_dirty=1;
			while(InputPad()&BTN_A) WaitVsync(1);
            if(!menu_cat){
                if(!cat_sel) setup_start();
                else{ menu_cat=cat_sel; menu_sel=0; }
                continue;
            }
            /* Grouped by category (cat_bounds[]); retain existing action IDs. */
            static const u8 actions[] PROGMEM={
                21,
                2,38,3,4,5,7,19,
                22,10,9,20,23,36,33,34,35,
#ifdef UNTOOL_NETWORK_OTA_TEST
                25,
#endif
                0,18,1,28,32,
                11,6,12,13,31,29,37,
#if UNTOOL_LAN_DEBUG
                27,
#endif
                30,14,8,24,26
            };
            u8 item=(u8)(pgm_read_byte(cat_bounds+menu_cat-1)+menu_sel);
            u8 action=pgm_read_byte(actions+item);
            /* These actions reset the module or transfer UART ownership. */
            if(action==6 || action==8 || action==20 || (action>=10 && action<=13)){
                esp_time_enabled=0; esp_time_utc[0]=0;
            }
			switch(action){
				case 0: do_enroll_uzenet(1); break;
				case 1: edit_uzenet_host(); break;
				case 2: setup_wifi(); break;
                case 3:
                case 4:
                case 5:
                    if(action==4?InputWifiPassword(g_cfg.pass,sizeof(g_cfg.pass),g_cfg.ssid):InputText(action==3?g_cfg.ssid:(action==4?g_cfg.pass:g_cfg.bssid),
                       action==3?sizeof(g_cfg.ssid):(action==4?sizeof(g_cfg.pass):sizeof(g_cfg.bssid)),action==4)) EspCfgChanged(1);
                    break;
				case 6: do_probe(); break;
				case 7: do_apply(); break;
				case 8: do_rom_info(); break;
				case 9: do_validate_fw(); break;
				case 10: if(do_flash_only()) setup_wifi(); break;
				case 11:
                case 20: EspToolLaunch(action==11?ESP_TOOL_CONSOLE:ESP_TOOL_UPDATE); break;
				case 12: (void)EspBootFlash(); UiLogWait(); break;
				case 13: (void)EspBootNormal(); if(HelpStateEnabled())EspToolLaunch(ESP_TOOL_HELP);else UiLogWait(); break;
				case 14: EspToolLaunch(ESP_TOOL_CONFIG); break;
                case 18: do_enroll_uzenet(0); break;
                case 19: do_ping(); break;
                case 21: setup_start(); break;
                case 22: do_update_app(); break;
                case 23: EspBootloaderUpgrade(); break;
                case 36: do_bl6_privacy(); break;
                case 24: EspToolLaunch(ESP_TOOL_DIAG); break;
                case 26: EspToolLaunch(ESP_TOOL_HELP); break;
                case 28: EspToolLaunch(ESP_TOOL_REPAIR); break;
                case 29: EspToolLaunch(ESP_TOOL_DISPLAY); break;
                case 37: EspToolLaunch(ESP_TOOL_TIMEZONE); break;
                case 38: EspToolLaunch(ESP_TOOL_WIFI_IMPORT); break;
                case 30: EspToolLaunch(ESP_TOOL_SUMMARY); break;
                case 31: EspToolLaunch(ESP_TOOL_RAM_TEST); break;
                case 32: EspToolLaunch(ESP_TOOL_SSL_IMPORT); break;
                /* 142 Save, 143 Restore flash (SDLOG); 144 Espressif FW (INSTALL). */
                case 33: case 34: case 35: EspToolLaunch(action+(ESP_TOOL_FLASH_SAVE-33)); break;
#if UNTOOL_LAN_DEBUG
                case 27: LanDebugScreenRun(); break;
#endif
#ifdef UNTOOL_NETWORK_OTA_TEST
                case 25: do_network_ota(); break;
#endif
			}
		}
		WaitVsync(1);
	}
}

#endif
