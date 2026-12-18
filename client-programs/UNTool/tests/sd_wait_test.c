#include <assert.h>
#include <stdio.h>
#include "platform_sd.h"
static FATFS *opened; static unsigned reads, file_reads; static u8 stuck;
u8 rcv_spi(void){reads++;return stuck?0:255;}
void WaitVsync(int n){(void)n;}
FRESULT pf_mount(FATFS *fs){opened=fs;return FR_OK;}
FRESULT pf_open(const char *p){(void)p;opened->fsize=4256768UL;return FR_OK;}
FRESULT pf_lseek(unsigned long pos){(void)pos;return FR_OK;}
FRESULT pf_read(void *dst,WORD len,WORD *br){(void)dst;file_reads++;*br=len;return FR_OK;}
int main(void){
 assert(EspSdOpen("UN_TOOL.UZE")); unsigned before=reads;
 assert(EspSdHasExactSize(4256768UL));assert(!EspSdHasExactSize(12));assert(reads==before);
 assert(EspSdFileSizeByRead("UN_TOOL.UZE")==4256768UL);assert(file_reads==0);
 stuck=1;reads=0;char b;assert(!EspSdRead(&b,1));assert(reads==65535);
 stuck=0;assert(EspSdOpen("UN_TOOL.UZE"));assert(EspSdRead(&b,1)==1);
 puts("PASS: SD idle timeout is bounded, errors propagate, remount recovers; size check does no I/O");
}
