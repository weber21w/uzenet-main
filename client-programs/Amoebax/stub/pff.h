#ifndef PFF_H
#define PFF_H
#include <stdint.h>
typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint16_t UINT;
typedef uint32_t DWORD;
typedef uint8_t FRESULT;
typedef struct { uint8_t dummy; } FATFS;
#define FR_OK 0u
#define FR_DISK_ERR 1u
#define FR_NOT_READY 3u
#define FR_NO_FILE 4u
#define FR_NOT_ENABLED 12u
FRESULT pf_mount(FATFS *fs);
FRESULT pf_open(const char *path);
FRESULT pf_read(void *dst, UINT len, WORD *br);
FRESULT pf_lseek(DWORD pos);
#endif
