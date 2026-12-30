/* FatFs uses drive-indexed APIs; the existing Petit FatFs driver keeps its
 * original ABI. Names are prefixed at compilation to avoid symbol clashes. */
#include "third_party/fatfs/ff.h"
#include "third_party/fatfs/diskio.h"
#include "untool_features.h"
extern unsigned char SerialDumpDiskInit(void);
extern unsigned char SerialDumpReadSector(DWORD,void*,unsigned short);
extern unsigned char SerialDumpWriteSector(DWORD,const void*);
#if UNTOOL_SERIAL_DUMP
void SerialDumpAllocProgress(void);
#else
static inline void SerialDumpAllocProgress(void){}
#endif
static DSTATUS status=STA_NOINIT;
DSTATUS disk_initialize(BYTE drive){return drive?STA_NOINIT:(status=SerialDumpDiskInit());}
DSTATUS disk_status(BYTE drive){return drive?STA_NOINIT:status;}
DRESULT disk_read(BYTE drive,BYTE* buffer,LBA_t sector,UINT count){
    if(drive||!count)return RES_PARERR;
    while(count--){if(!SerialDumpReadSector(sector++,buffer,512))return RES_ERROR;buffer+=512;SerialDumpAllocProgress();}
    return RES_OK;
}
DRESULT disk_write(BYTE drive,const BYTE* buffer,LBA_t sector,UINT count){
    if(drive||!count)return RES_PARERR;
    while(count--){if(!SerialDumpWriteSector(sector++,buffer))return RES_ERROR;buffer+=512;SerialDumpAllocProgress();}
    return RES_OK;
}
DRESULT disk_ioctl(BYTE drive,BYTE command,void* buffer){
    (void)buffer;return !drive&&command==CTRL_SYNC?RES_OK:RES_PARERR;
}
