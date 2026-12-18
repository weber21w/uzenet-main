/* Full FatFs owns file creation in the embedded SD helper. Do not include
 * Petit FatFs headers here: its FATFS type and ABI are deliberately separate. */
#include "third_party/fatfs/ff.h"
#include "diagnostics.h"
#include "ui_log.h"
#include "flash_text.h"
#include <stdio.h>
#include <string.h>

static u16 report_number;
static u8 report_error,report_stage,report_created;
static void filename(char* out,u8 size){
    if(!report_number)snprintf_P(out,size,PSTR("UN_DIAG.TXT"));
    else snprintf_P(out,size,PSTR("UN_D%04u.TXT"),report_number);
}
u8 __attribute__((noinline)) DiagExport(void){
    FIL file;char line[64],name[16];UINT written;
    FRESULT result=FR_INT_ERR;
    report_number=0;report_created=0;report_stage=0;
    UiProgressBegin();
    FATFS* fs=(FATFS*)UiProgressWorkspace();
    if(!fs||sizeof(*fs)>1024)goto finish;
    report_stage=1;result=f_mount(fs,"",1);
    if(result!=FR_OK)goto unmount;
    if(fs->fs_type!=FS_FAT16&&fs->fs_type!=FS_FAT32){result=FR_NO_FILESYSTEM;goto unmount;}
    report_stage=2;
    for(report_number=0;report_number<=9999;report_number++){
        filename(name,sizeof(name));
        result=f_open(&file,name,FA_WRITE|FA_CREATE_NEW);
        if(result!=FR_EXIST)break;
    }
    if(result!=FR_OK)goto unmount;
    report_created=1;report_stage=3;
    for(u16 row=0;row<DIAG_FILE_BYTES/64;row++){
        DiagFormatLine(row,line);
        u8 length=strlen(line);if(length>63)length=63;
        memset(line+length,' ',63-length);line[63]='\n';
        written=0;result=f_write(&file,line,sizeof(line),&written);
        if(result!=FR_OK||written!=sizeof(line)){
            if(result==FR_OK)result=FR_DENIED;
            break;
        }
        if(!(row&7)||row+1==DIAG_FILE_BYTES/64)
            UiProgressStats((row+1)/8,DIAG_FILE_BYTES/512);
    }
    {FRESULT close=f_close(&file);if(result==FR_OK){report_stage=4;result=close;}}
unmount:
    f_mount(0,"",0);
finish:
    report_error=(u8)result;UiProgressEnd();return result==FR_OK;
}
/* Result display buffers must not remain live while the FAT writer runs. */
static void __attribute__((noinline)) show_result(u8 saved){
    char name[16],line[64];filename(name,sizeof(name));
    UI_LOG_CLEAR("Save diagnostics");
    if(saved){
        snprintf_P(line,sizeof(line),PSTR("Saved %s on SD"),name);UiLogAdd(line);
        UI_LOG_ADD("New 32 KiB report; existing files preserved");
    }else{
        static const char stages[] PROGMEM="workspace\0mount\0create\0write\0close";
        char stage[12];UiCopy_P(stage,sizeof(stage),FlashText(stages,report_stage,4));
        snprintf_P(line,sizeof(line),PSTR("Save failed: SD result %u at %s"),report_error,stage);UiLogAdd(line);
        if(report_created){
            snprintf_P(line,sizeof(line),PSTR("Partial %s kept; retry creates a new report"),name);UiLogAdd(line);
        }
        UI_LOG_ADD("Check writable FAT16/32 and free space; no template needed");
    }
    UiLogWait();
}

void __attribute__((noinline)) DiagExportRun(void){show_result(DiagExport());}
