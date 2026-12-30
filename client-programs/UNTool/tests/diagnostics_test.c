#define _GNU_SOURCE
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "diagnostics.h"
#include "diag_hook.h"
static u8 ram[65536],present=1;
static u16 tick;
u16 GetVsyncCounter(void){return tick;}
u8 SpiRamInit(void){return present;}
void SpiRamWriteFrom(u8 bank,u16 address,void* p,u16 n){assert(bank==1&&address>=DIAG_BASE&&(u32)address+n<0xe000);memcpy(ram+address,p,n);}
void SpiRamReadInto(u8 bank,u16 address,void* p,u16 n){assert(bank==1&&address>=DIAG_BASE&&(u32)address+n<0xe000);memcpy(p,ram+address,n);}
int main(void){
 DiagInit(0);assert(!DiagCount());DiagInit(1);
 for(unsigned n=0;n<DIAG_CAPACITY+30;n++){tick=n;DiagRecord(DIAG_AT,7,2,n);}
 assert(DiagCount()==DIAG_CAPACITY);u8 r[8];assert(DiagRead(0,r));assert((r[0]|r[1]<<8)==30);assert(!DiagRead(DIAG_CAPACITY,r));
 for(u32 a=0;a<131072;a+=3989)if(a>=65536)ram[a-65536]=(u8)a;
 DiagInit(0);assert(DiagCount()==DIAG_CAPACITY);assert(DiagRead(0,r));
 assert(DiagCommand("AT+CIPSTART=\"SSL\",\"private.example\",1",0)==7);
 assert(DiagCommand(PSTR("AT+CIFSR"),1)==2);assert(!DiagCommand("AT+CIFSRfake",0));
 assert(DiagCommand(PSTR("AT+UZFW?"),1)==9);
 assert(!DiagCommand("AT+CWJAP=\"SSID\",\"password-secret\"",0));
 DiagAtResult("AT+CWJAP=\"SSID\",\"password-secret\"",0,1,123);
 assert(!memmem(ram,sizeof(ram),"password-secret",15));
 DiagModeChanged(2);assert(DiagRead(DiagCount()-1,r)&&r[2]==DIAG_START&&r[3]==6&&r[4]==2);
 ram[DIAG_BASE+10]^=1;DiagInit(0);assert(!DiagCount());
 /* CertDiagSnap save/load, checksum validation, and no-SPI-RAM guard */
 CertDiagSnap cd,got;memset(&cd,0,sizeof(cd));
 cd.phase=2;cd.code=4;cd.ssl_stage=3;cd.tls_err=-0x2700;cd.cert_flags=0x0200;cd.wifi_flags=0x1D;cd.heap_kb=22;cd.lt_stage=3;
 assert(!CertDiagLoad(&got));
 CertDiagSave(&cd);assert(CertDiagLoad(&got));
 assert(got.phase==2&&got.code==4&&got.tls_err==-0x2700&&got.cert_flags==0x0200&&got.wifi_flags==0x1D&&got.heap_kb==22);
 ram[CERT_DIAG_BASE+5]^=1;assert(!CertDiagLoad(&got));
 present=0;DiagInit(1);DiagRecord(1,1,1,1);assert(!DiagCount());
 CertDiagSave(&cd);assert(!CertDiagLoad(&got));
 puts("PASS: SPI trace ring wrap, persistent handoff, bounds, damaged metadata, cert diag snap and secret argument exclusion");
}
