#include "untool_features.h"
#include "diagnostics.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "esp_tools.h"
#include "bootloader.h"
#include "untool_version.h"
#include "uzenet_assoc.h"
#include "spiram.h"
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
static u8 format_pair_crumbs(char line[64]){
    if(SpiRamReadU8(1,PAIR_CRUMB_BASE)!=0xA5)return 0;
    char* p=line+snprintf_P(line,64,PSTR("Pairing:"));
    for(u8 i=1;i<PAIR_CRUMBS;i++)p+=snprintf_P(p,4,PSTR(" %02X"),SpiRamReadU8(1,PAIR_CRUMB_BASE+i));
    return 1;
}
static u8 format_cert_diag(char line[64]){
    CertDiagSnap s;
    if(!CertDiagLoad(&s))return 0;
    snprintf_P(line,64,PSTR("Cert P%u C%u ST%u E%04X T%c%04X CF%04X W%02X SF%u LT%u"),
        (unsigned)s.phase,(unsigned)s.code,(unsigned)s.ssl_stage,
        (unsigned)(u16)s.esp_err,s.tls_err<0?'-':' ',
        (unsigned)(u16)(s.tls_err<0?-s.tls_err:s.tls_err),
        (unsigned)(u16)s.cert_flags,(unsigned)s.wifi_flags,
        (unsigned)s.sysflash_err,(unsigned)(s.lt_stage==0xFFu?9u:s.lt_stage));
    return 1;
}
/* Pure, bounded report formatting, shared with the SD file-creation helper.
 * Only allowlisted metadata is emitted; never UART payloads or arguments. */
void __attribute__((noinline)) DiagFormatLine(u16 index,char line[64]){
    u16 count=DiagCount();
    line[0]=0;
    if(!index)strcpy_P(line,PSTR("UzeNet diagnostics"));
    else if(index==1)snprintf_P(line,64,PSTR("Tool %s build %lu; records %u"),UNTOOL_VERSION,(unsigned long)UNTOOL_BUILD,count);
    else if(index==2)EspBootloaderStatus(line,64);
    else if(index==3)strcpy_P(line,PSTR("Tick: Vsync modulo 65536 (60 ticks/sec); oldest first"));
    else if(index==4)strcpy_P(line,PSTR("kind 1=start 2=AT 3=SSL 4=result; stage is numeric ID"));
    else if(index==5)strcpy_P(line,PSTR("SSL stages: 0=wait 1=escape 2=status 3=resume 4=reply 5=OK"));
    else if(index==6)strcpy_P(line,PSTR("No command arguments, passwords, certificate or RX text"));
    else if(index==7)strcpy_P(line,PSTR("Start: 0=reset 1=IP 2/3=FW 4/5=WiFi error/RX 6=mode"));
    else if(index-8<count)format_record(line,index-8);
#if UNTOOL_CERT_DIAG
    else if(index==8u+count)(void)format_pair_crumbs(line);
    else if(index==9u+count)(void)format_cert_diag(line);
#endif
}

void __attribute__((noinline)) DiagRun(void){
    u16 top=0,count=DiagCount();u8 dirty=1;
    for(;;){
        if(dirty){
            UiClear();UI_PRINT(2,1,"Startup diagnostics");
            UI_PRINT(2,2,"[Up/Down] Scroll  (X)[3] Save to SD  (B)[2] Tools");
            char line[64];snprintf_P(line,sizeof(line),PSTR("%u records; Vsync ticks wrap at 65536"),count);UiPrint(2,3,line);
            u8 first_row=5;
            if(format_pair_crumbs(line))UiPrint(2,4,line);
            if(format_cert_diag(line)){UiPrint(2,5,line);first_row=6;}
            for(u8 row=0;row<16&&first_row+row<22&&top+row<count;row++){format_record(line,top+row);UiPrint(2,first_row+row,line);WaitVsync(1);}
            if(!count)UI_PRINT(2,first_row,"No trace: SPI RAM unavailable or no startup check yet");
            dirty=0;
        }
        u16 key=InputMenu();
        if(key&BTN_B)return;
        if((key&BTN_UP)&&top){top--;dirty=1;}
        if((key&BTN_DOWN)&&top+16<count){top++;dirty=1;}
        if(key&BTN_X){
            while(InputPad()&BTN_X)WaitVsync(1);
            EspToolLaunch(ESP_TOOL_DIAG_EXPORT);dirty=1;
        }
        while(InputPad()&key)WaitVsync(1);
        WaitVsync(1);
    }
}
