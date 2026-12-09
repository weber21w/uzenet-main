#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "diagnostics.h"
#include "platform_sd.h"
#include "ui_log.h"
static u8 disk[32768],workspace[1024];static u32 pos,size=32768;static int missing,fail,finalize_fail,writes;
u8 EspSdOpen(const char* name){assert(!strcmp(name,"/UN_DIAG.TXT"));pos=0;return !missing;}
u8 EspSdHasExactSize(u32 n){return n==size;}
u8 EspSdSeek(u32 n){pos=n;return 1;}
u16 EspSdRead(void* p,u16 n){memcpy(p,disk+pos,n);pos+=n;return n;}
FRESULT pf_write(const void* p,UINT n,UINT* wrote){*wrote=0;if(!n)return finalize_fail?(FRESULT)1:FR_OK;if(fail)return (FRESULT)1;assert(pos+n<=sizeof(disk));memcpy(disk+pos,p,n);pos+=n;*wrote=n;writes++;return FR_OK;}
void UiProgressBegin(void){}
void UiProgressEnd(void){}
u8* UiProgressWorkspace(void){return workspace;}
void UiProgressStats(u16 n,u16 total){(void)n;assert(total==64);}
void EspBootloaderStatus(char* p,u8 n){snprintf(p,n,"Bootloader test");}
u16 DiagCount(void){return 1;}
u8 DiagRead(u16 i,u8* p){assert(!i);u8 r[8]={0,0,2,7,2,42,0,0};memcpy(p,r,8);return 1;}
PGM_P UzenetSslFailureTextFor(u8 code){(void)code;return "Test SSL result";}
void UiCopy_P(char* p,u8 n,PGM_P s){snprintf(p,n,"%s",s);}
int main(void){
 memset(disk,' ',sizeof(disk));memcpy(disk,"UzeNet diagnostics",18);
 assert(DiagExport());assert(writes==64&&pos==32768);assert(strstr((char*)workspace,"password")==0);
 assert(!memcmp(disk,"UzeNet diagnostics",18));
 unsigned hit=0;for(unsigned n=0;n<sizeof(disk)-8;n++)if(!memcmp(disk+n,"CIPSTART",8))hit++;assert(hit==1);
 writes=0;missing=1;assert(!DiagExport()&&!writes);missing=0;
 size=1024;assert(!DiagExport()&&!writes);size=32768;
 disk[0]='X';assert(!DiagExport()&&!writes);disk[0]='U';
 fail=1;assert(!DiagExport());fail=0;finalize_fail=1;assert(!DiagExport());
 puts("PASS: fixed-size SD report, safe preflight, command names, missing/wrong file, write and flush failures");
}
