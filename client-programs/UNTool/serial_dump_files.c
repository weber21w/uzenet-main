#include "third_party/fatfs/ff.h"
#include "uzebox.h"
#include "ui_log.h"
#include "serial_dump.h"
#include "input_keyboard.h"
#include "ram_probe.h"
#include "untool_version.h"
#include <stdio.h>
static u16 alloc_tick,operations;
static void clear_progress(u16 done,u16 total){
    UiProgressUpdate("Clearing new capture allocation");UiProgressStats(done/2,total/2);
}
void SerialDumpAllocProgress(void){
    operations++;
    u16 now=GetVsyncCounter();
    if((u16)(now-alloc_tick)>=15){
        char line[48];snprintf_P(line,sizeof(line),PSTR("Preparing SD file %c  %u sectors checked"),"|/-\\"[(now/15)&3],operations);
        UiProgressUpdate(line);alloc_tick=now;
    }
}
/* This module must not include Petit FatFs headers: FATFS/FIL belong to the
 * full FatFs allocator, which exists only in this embedded helper. */
void __attribute__((noinline)) SerialDumpToggleRun(void){
    char name[16],line[64];
    if(SerialDumpEnabled()){
        SerialDumpStop();UI_LOG_CLEAR("SD Serial Dump stopped");
        snprintf_P(line,sizeof(line),PSTR("Capture: UNS%04u.BIN"),SerialDumpFile());UiLogAdd(line);
        if(SerialDumpError())UI_LOG_ADD("Capture incomplete: SD error or file full");
        else UI_LOG_ADD("Pending serial bytes saved; safe to remove SD after power-off");
        UiLogWait();return;
    }
    UiClear();UI_PRINT(2,1,UNTOOL_TITLE);UI_PRINT(2,3,"Enable SD Serial Dump");
    UI_PRINT(2,5,"Records raw TX/RX, baud, faults and helper transitions");
    UI_PRINT(2,7,"WARNING: dump can contain WiFi passwords and private keys");
    UI_PRINT(2,9,"Creates a new UNSnnnn.BIN capture (8 MiB reserved)");
    UI_PRINT(2,11,"Stop dump before removing SD; fresh start defaults to OFF");
    UI_PRINT(2,13,"Software capture; UART overflow and ROM loading cause gaps");
    UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Enable  (B)[2] Cancel");
    if(InputChooseAB()&BTN_B)return;
    if(RamDetectKiB()<128){UI_LOG_CLEAR("Need at least 128 KiB working SPI RAM");UiLogWait();return;}
    UiProgressBegin();UiProgressUpdate("Creating serial capture file...");
    FATFS* fs=(FATFS*)UiProgressWorkspace();
    FIL file;FRESULT result=FR_INT_ERR;u16 number=0;alloc_tick=GetVsyncCounter();operations=0;
    if(!fs||sizeof(*fs)>1024)goto finish;
    result=f_mount(fs,"",1);if(result!=FR_OK)goto finish;
    if(fs->fs_type!=FS_FAT16 && fs->fs_type!=FS_FAT32){result=FR_NO_FILESYSTEM;goto unmount;}
    for(number=1;number<=9999;number++){
        snprintf_P(name,sizeof(name),PSTR("UNS%04u.BIN"),number);
        result=f_open(&file,name,FA_WRITE|FA_CREATE_NEW);
        if(result!=FR_EXIST)break;
    }
    if(result!=FR_OK)goto unmount;
    result=f_expand(&file,DUMP_FILE_SECTORS*512UL,1);
    u32 start=fs->database+(u32)fs->csize*(file.obj.sclust-2);
    {FRESULT closed=f_close(&file);if(result==FR_OK)result=closed;}
    if(result==FR_OK&&!SerialDumpClearFile(start,DUMP_FILE_SECTORS,clear_progress))result=FR_DISK_ERR;
    if(result==FR_OK){
        u32 session=UNTOOL_BUILD^start^((u32)number<<16)^GetVsyncCounter();if(!session)session=1;
        if(!SerialDumpStart(start,DUMP_FILE_SECTORS,number,session))result=FR_DISK_ERR;
    }
unmount:
    f_mount(0,"",0);
finish:
    UiProgressEnd();UI_LOG_CLEAR("SD Serial Dump");
    if(result==FR_OK){
        snprintf_P(line,sizeof(line),PSTR("ON: %s"),name);UiLogAdd(line);
        UI_LOG_ADD("Select / 5 on MAIN SCREEN stops and saves capture");
    }else{
        snprintf_P(line,sizeof(line),PSTR("Not enabled; SD filesystem result %u"),(unsigned)result);UiLogAdd(line);
        UI_LOG_ADD("Need writable FAT16/32 and 8 MiB contiguous free space");
        UI_LOG_ADD("Existing captures kept; failed new file may remain");
    }
    UiLogWait();
}
