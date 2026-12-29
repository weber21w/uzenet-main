#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "third_party/fatfs/ff.h"
#include "diagnostics.h"
#include "untool_version.h"
#include "ui_log.h"
static int image,fail_write,fail_read,no_workspace,writes;
static u8 workspace[1024] __attribute__((aligned(16)));
u8 SerialDumpDiskInit(void){return 0;}
u8 SerialDumpReadSector(u32 n,void* out,u16 count){return !fail_read&&pread(image,out,count,(off_t)n*512)==count;}
u8 SerialDumpWriteSector(u32 n,const void* in){writes++;if(fail_write)return 0;return pwrite(image,in,512,(off_t)n*512)==512;}
void SerialDumpAllocProgress(void){}
void UiProgressBegin(void){memset(workspace,0,sizeof(workspace));}
void UiProgressEnd(void){}
u8* UiProgressWorkspace(void){return no_workspace?0:workspace;}
void UiProgressStats(u16 n,u16 total){assert(n<=total&&total==64);}
void EspBootloaderStatus(char* p,u8 n){snprintf(p,n,"Bootloader test");}
u16 DiagCount(void){return 1;}
u8 DiagRead(u16 i,u8* p){assert(!i);u8 r[8]={0,0,2,7,2,42,0,0};memcpy(p,r,8);return 1;}
u8 SpiRamReadU8(u8 bank,u16 addr){assert(bank==1);if(addr==PAIR_CRUMB_BASE)return 0xA5;return (u8)(addr-PAIR_CRUMB_BASE);}
u8 CertDiagLoad(CertDiagSnap* s){memset(s,0,sizeof(*s));s->magic=CERT_DIAG_MAGIC;s->phase=2;s->code=4;s->ssl_stage=3;s->tls_err=-0x2700;s->cert_flags=0x0200;s->wifi_flags=0x1D;s->lt_stage=0xFF;return 1;}
PGM_P UzenetSslFailureTextFor(u8 code){(void)code;return "Test SSL result";}
void UiCopy_P(char* p,u8 n,PGM_P s){snprintf(p,n,"%s",s);}
static void seed(const char* name,const char* data){FIL f;UINT n;assert(f_open(&f,name,FA_WRITE|FA_CREATE_NEW)==FR_OK);assert(f_write(&f,data,strlen(data),&n)==FR_OK&&n==strlen(data));assert(f_close(&f)==FR_OK);}
static void check(const char* name,const char* expected){FIL f;char data[64];UINT n;assert(f_open(&f,name,FA_READ)==FR_OK);assert(f_read(&f,data,sizeof(data),&n)==FR_OK&&n==strlen(expected)&&!memcmp(data,expected,n));assert(f_close(&f)==FR_OK);}
static void report(const char* name){
 FIL f;char data[32769];UINT n;assert(f_open(&f,name,FA_READ)==FR_OK&&f.obj.objsize==32768);
 assert(f_read(&f,data,32768,&n)==FR_OK&&n==32768);data[n]=0;assert(f_close(&f)==FR_OK);
 char build[32];snprintf(build,sizeof(build),"build %lu",(unsigned long)UNTOOL_BUILD);
 assert(strstr(data,"UzeNet diagnostics")&&strstr(data,build)&&strstr(data,"CIPSTART"));
 assert(strstr(data,"Pairing: 01 02 03")&&strstr(data,"Cert P2 C4 ST3 E0000 T-2700 CF0200 W1D SF0 LT9"));
 assert(!strstr(data,"private key"));for(unsigned i=63;i<32768;i+=64)assert(data[i]=='\n');
}
int main(int argc,char** argv){
 assert(argc==3);image=open(argv[1],O_RDWR);assert(image>=0);FATFS fs;
 assert(f_mount(&fs,"",1)==FR_OK);seed("UN_TOOL.UZE","installed ROM");seed("USER.TXT","user data");
 int existing=!strcmp(argv[2],"existing");if(existing)seed("UN_DIAG.TXT","unrelated existing file");f_mount(0,"",0);
 assert(DiagExport());assert(f_mount(&fs,"",1)==FR_OK);report(existing?"UN_D0001.TXT":"UN_DIAG.TXT");f_mount(0,"",0);
 assert(DiagExport());assert(f_mount(&fs,"",1)==FR_OK);report(existing?"UN_D0002.TXT":"UN_D0001.TXT");if(existing)check("UN_DIAG.TXT","unrelated existing file");f_mount(0,"",0);
 writes=0;no_workspace=1;assert(!DiagExport()&&!writes);no_workspace=0;
 fail_read=1;assert(!DiagExport());fail_read=0;
 fail_write=1;assert(!DiagExport());fail_write=0;assert(DiagExport());
 assert(f_mount(&fs,"",1)==FR_OK);check("UN_TOOL.UZE","installed ROM");check("USER.TXT","user data");report(existing?"UN_D0001.TXT":"UN_DIAG.TXT");
 /* Fill the remaining clusters, including fractional MiB space, so a report
  * cannot fit. A short successful f_write must still fail the export. */
 FIL filler;UINT n;char block[512]={0};assert(f_open(&filler,"FULL.BIN",FA_WRITE|FA_CREATE_NEW)==FR_OK);
 for(;;){assert(f_write(&filler,block,sizeof(block),&n)==FR_OK);if(n!=sizeof(block))break;}
 assert(f_close(&filler)==FR_OK);f_mount(0,"",0);assert(!DiagExport());
 assert(f_mount(&fs,"",1)==FR_OK);check("UN_TOOL.UZE","installed ROM");check("USER.TXT","user data");report(existing?"UN_D0001.TXT":"UN_DIAG.TXT");f_mount(0,"",0);close(image);
 puts("PASS: new/numbered reports, existing file preservation, write/full-disk/workspace failures with real FatFs");
}
