#include "diagnostics.h"
#include "platform_sd.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "esp_tools.h"
#include "bootloader.h"
#include "untool_version.h"
#include "uzenet_assoc.h"
#include <string.h>
#include <stdio.h>
static const char commands[] PROGMEM="other (arguments omitted)\0AT\0CIFSR\0CIPSTATUS\0CIPSEND\0RST\0GMR\0CIPSTART\0UNDIAG\0UZFW\0";
static PGM_P command_name(u8 id){PGM_P p=commands;if(id>9)id=0;while(id--){while(pgm_read_byte(p++)){}}return p;}
static void format_record(char* out,u16 index){
    u8 r[8];if(!DiagRead(index,r)){strcpy_P(out,PSTR("Invalid trace record"));return;}
    u16 tick=(u16)r[0]|(u16)r[1]<<8,value=(u16)r[5]|(u16)r[6]<<8;
    if(r[2]==DIAG_AT){char name[29];UiCopy_P(name,sizeof(name),command_name(r[3]));
        snprintf_P(out,64,PSTR("%5u AT %-26s %s rx=%u"),tick,name,r[4]==0?"OK":r[4]==1?"ERROR":"TIMEOUT",value);
    }else if(r[2]==DIAG_SSL){
        static const char names[] PROGMEM="Automatic raw reply\0Escape to AT\0SSL socket status\0Resume passthrough\0Server reply\0Saved SSL active";
        PGM_P p=names;u8 id=r[3];if(id>5)id=0;while(id--){while(pgm_read_byte(p++)){}}
        char name[29];UiCopy_P(name,sizeof(name),p);
        snprintf_P(out,64,PSTR("%5u SSL %-25s attempt=%u"),tick,name,r[4]);
    }else if(r[2]==DIAG_START && r[3]==4){
        snprintf_P(out,64,PSTR("%5u WiFi step=%u result=%u join=%u"),tick,r[4],value>>8,value&255);
    }else if(r[2]==DIAG_START && r[3]==5){
        snprintf_P(out,64,PSTR("%5u WiFi received bytes=%u"),tick,value);
    }else if(r[2]==DIAG_START && r[3]==6){
        snprintf_P(out,64,PSTR("%5u ESP mode=%u (0=? 1=AT 2=tunnel 3=ROM)"),tick,r[4]);
    }else if(r[2]==DIAG_RESULT){
        char reason[46];UiCopy_P(reason,sizeof(reason),UzenetSslFailureTextFor(r[4]));
        snprintf_P(out,64,PSTR("%5u %s (%us)"),tick,reason,value/60);
    }else snprintf_P(out,64,PSTR("%5u kind=%u stage=%u result=%u value=%u"),tick,r[2],r[3],r[4],value);
}
/* Petit FatFs writes existing allocations only: never touch a missing/wrong file. */
u8 DiagExport(void){
    char line[64];u8 prefix[18];UINT written;
    if(!EspSdOpen("/UN_DIAG.TXT")||!EspSdHasExactSize(DIAG_FILE_BYTES)||EspSdRead(prefix,sizeof(prefix))!=sizeof(prefix)||memcmp_P(prefix,PSTR("UzeNet diagnostics"),18)||!EspSdSeek(0))return 0;
    UiProgressBegin();u8* sector=UiProgressWorkspace();u8 ok=1;
    for(u16 base=0;base<DIAG_FILE_BYTES/64;base+=8){
        memset(sector,' ',512);
        for(u8 row=0;row<8;row++){
            u16 index=base+row;line[0]=0;
            if(!index)strcpy_P(line,PSTR("UzeNet diagnostics"));
            else if(index==1)snprintf_P(line,sizeof(line),PSTR("Tool %s build %lu; records %u"),UNTOOL_VERSION,(unsigned long)UNTOOL_BUILD,DiagCount());
            else if(index==2)EspBootloaderStatus(line,sizeof(line));
            else if(index==3)strcpy_P(line,PSTR("Tick: Vsync modulo 65536 (60 ticks/sec); oldest first"));
            else if(index==4)strcpy_P(line,PSTR("kind 1=start 2=AT 3=SSL 4=result; stage is numeric ID"));
            else if(index==5)strcpy_P(line,PSTR("SSL stages: 0=wait 1=escape 2=status 3=resume 4=reply 5=OK"));
            else if(index==6)strcpy_P(line,PSTR("No command arguments, passwords, certificate or RX text"));
            else if(index==7)strcpy_P(line,PSTR("Start: 0=reset 1=IP 2/3=FW 4/5=WiFi error/RX 6=mode"));
            else if(index-8<DiagCount())format_record(line,index-8);
            u8 n=strlen(line);if(n>63)n=63;memcpy(sector+row*64,line,n);sector[row*64+63]='\n';
        }
        written=0;
        if(pf_write(sector,512,&written)!=FR_OK||written!=512){ok=0;break;}
        UiProgressStats(base/8,DIAG_FILE_BYTES/512);
    }
    written=0;if(pf_write(0,0,&written)!=FR_OK)ok=0;
    UiProgressEnd();return ok;
}
void DiagRun(void){
    u16 top=0,count=DiagCount();u8 dirty=1;
    for(;;){
        if(dirty){
            UiClear();UI_PRINT(2,1,"Startup diagnostics");
            UI_PRINT(2,2,"[Up/Down] Scroll  (X)[3] Save to SD  (B)[2] Tools");
            char line[64];snprintf_P(line,sizeof(line),PSTR("%u records; Vsync ticks wrap at 65536"),count);UiPrint(2,3,line);
            for(u8 row=0;row<16&&top+row<count;row++){format_record(line,top+row);UiPrint(2,5+row,line);WaitVsync(1);}
            if(!count)UI_PRINT(2,5,"No trace: SPI RAM unavailable or no startup check yet");
            dirty=0;
        }
        u16 key=InputMenu();
        if(key&BTN_B)return;
        if((key&BTN_UP)&&top){top--;dirty=1;}
        if((key&BTN_DOWN)&&top+16<count){top++;dirty=1;}
        if(key&BTN_X){
            UI_LOG_CLEAR("Save diagnostics");
            if(DiagExport())UI_LOG_ADD("Saved UN_DIAG.TXT on SD");
            else {UI_LOG_ADD("Save failed; need supplied 32 KiB UN_DIAG.TXT");UI_LOG_ADD("Check card and file; retry to replace partial log");}
            UiLogWait();dirty=1;
        }
        while(InputPad()&key)WaitVsync(1);
        WaitVsync(1);
    }
}
