#ifndef PFF_HOST_TEST_H
#define PFF_HOST_TEST_H
#include <stdint.h>
typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef unsigned int UINT;
typedef int FRESULT;
typedef struct { DWORD fptr; DWORD fsize; DWORD org_clust; DWORD curr_clust; DWORD dsect; } FATFS;
#define FR_OK 0
FRESULT pf_mount(FATFS* fs);
FRESULT pf_open(const char* path);
FRESULT pf_read(void* buff, UINT btr, UINT* br);
FRESULT pf_lseek(DWORD ofs);
#endif
