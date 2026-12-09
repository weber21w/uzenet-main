#ifndef DOOM_HOST_PFF_H
#define DOOM_HOST_PFF_H
#include <stdint.h>
typedef uint32_t DWORD;typedef unsigned int UINT;typedef uint8_t FRESULT;
typedef struct {uint8_t unused;} FATFS;
enum {FR_OK,FR_NOT_READY};
FRESULT pf_mount(FATFS *fs);
FRESULT pf_open(const char *name);
FRESULT pf_read(void *data,UINT size,UINT *read);
FRESULT pf_lseek(DWORD offset);
#endif
