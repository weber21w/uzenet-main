/* Preserve the production SD implementation; record the actual mount error. */
#include "platform_sd.h"
FRESULT BenchMount(FATFS* fs);
void BenchMountLog(u8 result);
#define pf_mount BenchMount
#include "../../../platform_sd.c"
#undef pf_mount
FRESULT BenchMount(FATFS* fs){
 FRESULT result=pf_mount(fs);BenchMountLog((u8)result);return result;
}
