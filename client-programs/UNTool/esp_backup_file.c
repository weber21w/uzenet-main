/* Full FatFs side of Save ESP flash: creates a new contiguous ESPBKnnn.BIN.
 * Like serial_dump_files.c, this module must not include Petit FatFs. */
#include "third_party/fatfs/ff.h"
#include "esp_backup.h"
#include <stdio.h>

u32 EspBackupCreate(u8* workspace,u32 bytes,u16* number){
    FATFS* fs=(FATFS*)workspace;FIL file;char name[13];u32 start=0;
    if(sizeof(*fs)>ESP_BACKUP_FATFS_BYTES || f_mount(fs,"",1)!=FR_OK)return 0;
    if(fs->fs_type==FS_FAT16 || fs->fs_type==FS_FAT32){
        FRESULT result=FR_EXIST;
        for(*number=1;*number<=ESP_BACKUP_MAX && result==FR_EXIST;){
            EspBackupName(name,*number);
            result=f_open(&file,name,FA_WRITE|FA_CREATE_NEW);
            if(result==FR_EXIST)++*number;
        }
        if(result==FR_OK){
            /* Contiguous, so the copy can be written by raw sector number. */
            if(f_expand(&file,bytes,1)==FR_OK)start=fs->database+(u32)fs->csize*(file.obj.sclust-2);
            if(f_close(&file)!=FR_OK)start=0;
        }
    }
    f_mount(0,"",0);
    return start;
}
