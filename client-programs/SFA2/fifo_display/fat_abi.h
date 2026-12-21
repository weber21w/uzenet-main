#ifndef SFA2_FAT_ABI_H
#define SFA2_FAT_ABI_H
#include <stddef.h>
#include <petitfatfs/pff.h>
#if PF_FS_FAT12 || !PF_FS_FAT16 || !PF_FS_FAT32 || PF_USE_WRITE || PF_USE_DIR || !PF_USE_READ || !PF_USE_LSEEK
#error SFA2 assembly FAT implements the read-only FAT16/FAT32 game profile
#endif
_Static_assert(sizeof(FATFS)==42 && sizeof(CLUST)==4 && sizeof(UINT)==2,
               "assembly FAT scalar layout");
_Static_assert(offsetof(FATFS,fs_type)==0 && offsetof(FATFS,flag)==1 &&
               offsetof(FATFS,csize)==2 && offsetof(FATFS,n_rootdir)==4 &&
               offsetof(FATFS,n_fatent)==6 && offsetof(FATFS,fatbase)==10 &&
               offsetof(FATFS,dirbase)==14 && offsetof(FATFS,database)==18 &&
               offsetof(FATFS,fptr)==22 && offsetof(FATFS,fsize)==26 &&
               offsetof(FATFS,org_clust)==30 && offsetof(FATFS,curr_clust)==34 &&
               offsetof(FATFS,dsect)==38,"assembly FAT field offsets");
_Static_assert(FR_OK==0 && FR_DISK_ERR==1 && FR_NOT_READY==2 && FR_NO_FILE==3 &&
               FR_NOT_OPENED==4 && FR_NOT_ENABLED==5 && FR_NO_FILESYSTEM==6 &&
               FA_OPENED==1 && FS_FAT16==2 && FS_FAT32==3,"assembly FAT constants");
#endif
