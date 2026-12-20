#ifndef HOST_PFF_H
#define HOST_PFF_H
#include <stdint.h>
typedef uint16_t UINT;
typedef uint32_t DWORD;
typedef uint8_t FRESULT;
typedef struct { DWORD fsize, org_clust; } FATFS;
#define FR_OK 0
#define FR_NO_FILE 3
FRESULT pf_mount(FATFS *fs);
FRESULT pf_open(const char *path);
FRESULT pf_read(void *buff, UINT btr, UINT *br);
FRESULT pf_write(const void *buff, UINT btw, UINT *bw);
FRESULT pf_lseek(DWORD ofs);
#endif
