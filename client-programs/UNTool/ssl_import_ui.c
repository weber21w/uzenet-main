#include "ssl_import.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "platform_uart.h"
#include "esp_at_cmd.h"
#include "esp_cfg.h"
#include "uzenet_config.h"
#include "uzenet_ca.h"
#include "uzenet_assoc.h"
#include "ram_probe.h"
#include "serial_dump.h"
#include "untool_version.h"
#include <string.h>

static void status(PGM_P text){
    char line[28];UiCopy_P(line,sizeof(line),text); /* the stage shows 27 columns */
    UiProgressUpdate(line);UiProgressStats(0,0);
}
static void progress(const char* text,u16 current,u16 total){
    UiProgressUpdateCount(text,current,total);UiProgressStats((current+1023u)>>10,(total+1023u)>>10);
}
/* The import runs in phases, each with its own frame, so only one phase's
 * buffers are on the stack at a time (the install and verify chains are the
 * deepest in this tool). */
static void load_host(char* host){
    if(!UzenetConfigLoadHost(host))strcpy_P(host,PSTR("uzenet.us"));
}
static u8 __attribute__((noinline)) confirm(UzenetCertImages* images,u32* roots_size){
    char host[UZENET_HOST_BYTES];load_host(host);
    UI_LOG_CLEAR("Read SSL.CRT from SD");
    SslImportResult result=SslImportRead(images);
    if(result!=SSL_IMPORT_OK){UiLogAdd_P(SslImportResultText(result));UiLogWait();return 0;}
    UzenetCaResult ca=UzenetCaValidate(UZENET_CA_PATH,roots_size);
    if(ca!=UZCA_OK){UiLogAdd_P(UzenetCaResultText_P(ca));UI_LOG_ADD("Import stopped; ESP credentials unchanged");UiLogWait();return 0;}
    UiClear();UI_PRINT(2,1,UNTOOL_TITLE);UI_PRINT(2,3,"Import SSL.CRT from SD");
    UiPrint(2,5,host);
    UI_PRINT(2,7,"Certificate + private key file format checked");
    UI_PRINT(2,9,"Replace this ESP's saved device identity?");
    UI_PRINT(2,11,"Writes bundled trust roots, cert and key");
    UI_PRINT(2,13,"Then saves SSL auto-connect and verifies server");
    UI_PRINT(2,15,"Requires WiFi; no signup request is sent");
    UI_PRINT(2,17,"Keep SSL.CRT private; remove from SD after use");
    UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Install  (B)[2] Cancel");
    return !(InputChooseAB()&BTN_B);
}
static u8 __attribute__((noinline)) prepare_esp(void){
    EspUartReopen(g_cfg.at_baud);
    if(!EspAtEnsureCommandMode()){
        UI_LOG_CLEAR("AT unavailable; no credentials written");UiLogWait();return 0;
    }
    if(!EspAtFirmwareCurrent()){
        UI_LOG_CLEAR("Install Uzenet FW first; no credentials written");UiLogWait();return 0;
    }
    esp_time_enabled=0;esp_time_utc[0]=0;
    if(!EspAtWifiConnected()){
        UI_LOG_CLEAR("Connect WiFi first; no credentials written");UiLogWait();return 0;
    }
    EspAtResult at;
    if(!EspAtRun_P(PSTR("AT+CIPCLOSE"),90,&at)){
        /* Already-closed single sockets return ERROR. AT mode is known. */
        if(!EspAtRun_P(PSTR("AT"),90,&at)){
            UI_LOG_CLEAR("AT unavailable; no credentials written");UiLogWait();return 0;
        }
    }
    return 1;
}
static u8 __attribute__((noinline)) install(const UzenetCertImages* images,u32 roots_size){
    UiProgressBegin();status(PSTR("Install server trust roots"));
    UzenetCaResult ca=UzenetCaInstall(UZENET_CA_PATH,(u16)roots_size,progress);
    UzenetCertResult cert=UZCERT_OK;
    if(ca==UZCA_OK){
        status(PSTR("Install imported device identity"));
        cert=UzenetCertInstallSpi(SSL_IMPORT_BANK,images,progress);
    }
    UiProgressEnd();
    if(ca!=UZCA_OK||cert!=UZCERT_OK){
        UI_LOG_CLEAR("SSL.CRT import result");
        UiLogAdd_P(ca!=UZCA_OK?UzenetCaResultText_P(ca):UzenetCertResultText_P(cert));
        UI_LOG_ADD("PKI write incomplete; saved identity not verified");
        UI_LOG_ADD("Re-import the complete file before relying on SSL");UiLogWait();return 0;
    }
    return 1;
}
static void __attribute__((noinline)) verify(void){
    char host[UZENET_HOST_BYTES];load_host(host);
    UiProgressBegin();esp_apply_progress=status;
    UzenetAssocResult verified=UzenetConfigureAndVerifySavedLink(host);
    esp_apply_progress=0;UiProgressEnd();
    UI_LOG_CLEAR("SSL.CRT import result");
    UiLogAdd_P(UzenetAssocResultText_P(verified));
    if(verified==UZASSOC_OK){
        g_cfg.at_baud=9600UL;
        UI_LOG_ADD("IMPORT COMPLETE - saved SSL verified");
        UI_LOG_ADD("Device ready - SETUP COMPLETE!");
    }else{
        UI_LOG_ADD("Credentials installed; SSL not verified");
        UI_LOG_ADD("Check network / certificate; use Repair saved SSL");
    }
    UI_LOG_ADD("Remove private SSL.CRT from SD after use");UiLogWait();
}
static void run(void){
    UzenetCertImages images;u32 roots_size;
    if(!confirm(&images,&roots_size) || !prepare_esp())return;
    if(!install(&images,roots_size))return;
    /* Do not retain an extra staged copy while waiting for the network. */
    SslImportClear();
    verify();
}
/* Keep the import frame out of main: the ROM loader needs its own 512-byte
 * sector buffer after this returns. LTO must not keep both frames alive. */
void __attribute__((noinline)) SslImportRun(void){
    if(RamDetectKiB()<128||!SerialDumpRamInit()){
        UI_LOG_CLEAR("Read SSL.CRT from SD");
        UiLogAdd_P(SslImportResultText(SSL_IMPORT_NO_RAM));UiLogWait();return;
    }
    run();SslImportClear();
}
