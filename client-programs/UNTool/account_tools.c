#include "account_tools.h"
#include "input_text.h"
#include "input_keyboard.h"
#include "ui_log.h"
#include "uzenet_assoc.h"
#include "esp_device.h"
#ifdef __AVR__
#include "esp_tools.h"
#endif
#include "spiram.h"
#include <string.h>

static void wipe(void* memory,u16 size){ volatile u8* p=memory; while(size--) *p++=0; }

static UzenetEnrollResult request(const char* host,PGM_P action,const char* token,
    const char* first,const char* second,UzenetEnrollInfo* info){
    UiProgressBegin();
    UzenetEnrollResult er=UzenetAccountRequest(host,action,token,first,second,0,info);
    UiProgressEnd(); return er;
}

/* Reports are bounded ASCII in SPI RAM, leaving SRAM for UART/video/stack. */
static void report(const UzenetEnrollInfo* info){
    u16 offset=0,address=UzenetEnrollCertAddress(info);
    do{
        char line[75]; u8 y=2;
        UiClear();
        while(offset<info->cert_len && y<19){
            u8 n=0;
            while(offset<info->cert_len && n<sizeof(line)-1){
                u8 c=SpiRamReadU8(UZENET_ENROLL_STAGE_BANK,address+offset++);
                if(c=='\n') break;
                line[n++]=(c>=32 && c<=126)?c:'?';
            }
            line[n]=0; UiPrint(2,y++,line);
        }
        if(offset<info->cert_len){
            UI_PRINT(2,21,"(A)[1] More  (B)[2] Stop");
            if(InputChooseAB()&BTN_B) break;
        }
    }while(offset<info->cert_len);
}

static u16 choice(void){
    while(InputPad()&(BTN_A|BTN_B|BTN_X|BTN_Y)) WaitVsync(1);
    u16 j;
    do { WaitVsync(1); j=InputMenu(); }while(!(j&(BTN_A|BTN_B|BTN_X|BTN_Y)));
    while(InputPad()&(BTN_A|BTN_B|BTN_X|BTN_Y)) WaitVsync(1);
    return j;
}

static u8 input(char* text,u8 size,PGM_P title){
    text[0]=0; return InputTextPrompt(text,size,0,title) && text[0];
}

u8 __attribute__((noinline)) AccountToolsMenu(const char* host){
    for(;;){
        UiClear(); UI_PRINT(2,2,"DEVICE TOOLS");
        UI_PRINT(2,5,"(A)[1] Account devices / repair");
        UI_PRINT(2,7,"(X)[3] Guided diagnostics (this ESP)");
        UI_PRINT(2,9,"(Y)[4] Back");
        u16 j=choice();
        if(j&BTN_A) return 1;
        if(j&BTN_Y) return 0;
        if(j&BTN_X){
#ifdef __AVR__
            EspToolLaunch(ESP_TOOL_DIAG);
#else
            EspDeviceDiagnostics(host);
#endif
        }
    }
}

u8 __attribute__((noinline)) AccountTools(const char* host,UzenetEnrollInfo* info,UzenetEnrollResult* result){
    struct { char password[129],token[44],name[41],id[11]; } entry;
    UzenetEnrollResult er=UZENROLL_BAD_REPLY;
    u8 credential=0;
    memset(&entry,0,sizeof(entry));
    if(!input(entry.name,14,PSTR("Device tools: UzeNet player name"))) goto done;
    if(!InputTextPrompt(entry.password,sizeof(entry.password),1,PSTR("UzeNet account password"))) goto done;
    er=request(host,PSTR("MANAGE"),entry.name,entry.password,0,info);
    wipe(entry.password,sizeof(entry.password));
    if(er!=UZENROLL_PAIR_STARTED || info->cert_len!=43) goto error;
    SpiRamReadInto(UZENET_ENROLL_STAGE_BANK,UzenetEnrollCertAddress(info),entry.token,43);
    for(;;){
        er=request(host,PSTR("DEVICES"),entry.token,0,0,info);
        if(er!=UZENROLL_ACCOUNT_DATA) goto error;
        report(info);
        UI_PRINT(2,20,"(A)[1] Device  (B)[2] Resume invite");
        UI_PRINT(2,22,"(X)[3] Diagnostics  (Y)[4] Exit");
        u16 j=choice();
        if(j&BTN_Y) goto done;
        if(j&BTN_X){
#ifdef __AVR__
            EspToolLaunch(ESP_TOOL_DIAG);
#else
            EspDeviceDiagnostics(host);
#endif
            continue;
        }
        if(!input(entry.id,sizeof(entry.id),(j&BTN_B)?PSTR("Pending INVITE ID to resume"):PSTR("DEVICE ID to inspect"))) continue;
        if(j&BTN_B){
            UiClear(); UI_PRINT(2,2,"Pending invite ID:"); UiPrint(24,2,entry.id);
            UI_PRINT(2,3,"Resume setup on THIS ESP?");
            UI_PRINT(2,6,"(A)[1] Resume  (B)[2] Cancel");
            if(InputChooseAB()&BTN_B) continue;
            er=request(host,PSTR("RESUME"),entry.token,entry.id,0,info);
            break;
        }
        er=request(host,PSTR("STATUS"),entry.token,entry.id,0,info);
        if(er!=UZENROLL_ACCOUNT_DATA) goto error;
        report(info);
        UI_PRINT(2,20,"(A)[1] Repair/renew  (B)[2] List");
        UI_PRINT(2,22,"(X)[3] Rename  (Y)[4] Exit");
        j=choice();
        if(j&BTN_Y) goto done;
        if(j&BTN_X){
            if(!input(entry.name,sizeof(entry.name),PSTR("NAME THIS DEVICE"))) continue;
            er=request(host,PSTR("RENAME"),entry.token,entry.id,entry.name,info);
            if(er!=UZENROLL_ACCOUNT_DATA) goto error;
            continue;
        }
        if(j&BTN_B) continue;
        er=request(host,PSTR("FINGERPRINT"),entry.token,entry.id,0,info);
        if(er!=UZENROLL_ACCOUNT_ID || info->cert_len!=40) goto error;
        /* Reuse the cleared password workspace: nonce[8], expected SHA256[32],
         * observed SHA256[32]. No additional large SRAM buffer. */
        SpiRamReadInto(UZENET_ENROLL_STAGE_BANK,UzenetEnrollCertAddress(info),entry.password,40);
        UiClear(); UI_PRINT(2,3,"Checking connected ESP identity...");
        EspDeviceResult identity=EspDeviceIdentity(host,(const u8*)entry.password,(u8*)entry.password+40);
        u8 match=identity==ESP_DEVICE_OK && !memcmp(entry.password+8,entry.password+40,32);
        if(identity==ESP_DEVICE_OK && !match){
            UI_LOG_CLEAR("DEVICE MISMATCH - repair blocked");
            UI_LOG_ADD("Connected ESP has a different certificate.");
            UI_LOG_ADD("Select its correct account entry.");
            UiLogWait(); wipe(entry.password,sizeof(entry.password)); continue;
        }
        wipe(entry.password,sizeof(entry.password));
        if(!match){
            if(identity==ESP_DEVICE_RESTORE){
                UI_LOG_CLEAR("Restore failed - restart ESP"); UiLogWait(); goto done;
            }
            UiClear(); UI_PRINT(2,3,"Device identity could not be verified.");
            UI_PRINT(2,6,"Old Room server, expired/damaged cert,");
            UI_PRINT(2,8,"or network failure can prevent this check.");
            UI_PRINT(2,11,"Use diagnostics first. To repair anyway,");
            UI_PRINT(2,13,"type the selected DEVICE ID to confirm.");
            UI_PRINT(2,16,"(A)[1] Continue  (B)[2] Cancel");
            if(InputChooseAB()&BTN_B) continue;
            if(!input(entry.name,11,PSTR("Confirm selected DEVICE ID")) || strcmp(entry.name,entry.id)) continue;
        }
        UiClear(); UI_PRINT(2,2,"Selected device ID:"); UiPrint(24,2,entry.id);
        UiPrint_P(2,4,match?PSTR("CONNECTED ESP: IDENTITY MATCHED"):PSTR("MANUAL ID OVERRIDE - not verified"));
        UI_PRINT(2,3,"Replace certificate on THIS ESP?");
        UI_PRINT(2,6,"Old certificate stays valid until");
        UI_PRINT(2,8,"the new one connects successfully.");
        UI_PRINT(2,11,"Keep the device name.");
        UI_PRINT(2,14,"(A)[1] Repair  (B)[2] Cancel");
        if(InputChooseAB()&BTN_B) continue;
        er=request(host,PSTR("REPAIR"),entry.token,entry.id,0,info);
        break;
    }
    if(er!=UZENROLL_PAIR_STARTED || info->cert_len!=43) goto error;
    SpiRamReadInto(UZENET_ENROLL_STAGE_BANK,UzenetEnrollCertAddress(info),entry.token,43);
    entry.token[43]=0;
    UiProgressBegin(); er=UzenetPairRequest(host,entry.token,info); UiProgressEnd();
    if(er!=UZENROLL_OK) goto error;
    credential=1; *result=er;
    goto done;
error:
    UI_LOG_CLEAR("Device tools"); UiLogAdd_P(UzenetEnrollResultText_P(er));
    if(er==UZENROLL_ACCOUNT_FAILED){
        UzenetEnrollReadName(info,entry.name,sizeof(entry.name)); UiLogAdd(entry.name);
    }
    UiLogWait();
done:
    wipe(&entry,sizeof(entry)); return credential;
}
