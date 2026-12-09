#ifndef PFF_H
#define PFF_H
typedef struct { unsigned long fsize; } FATFS;
typedef unsigned short WORD;
typedef unsigned short UINT;
typedef unsigned char FRESULT;
#define FR_OK 0
FRESULT pf_mount(FATFS* fs);
FRESULT pf_open(const char* path);
FRESULT pf_lseek(unsigned long pos);
FRESULT pf_read(void* dst,WORD len,WORD* br);
FRESULT pf_write(const void* src,UINT len,UINT* written);
#endif
