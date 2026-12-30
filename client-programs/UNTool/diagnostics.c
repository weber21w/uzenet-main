#include "vsync_ticks.h"
#include "flash_text.h"
#include "serial_dump.h"
#include "diagnostics.h"
#include "spiram.h"
#include <string.h>
static u16 head,count;
static u8 enabled;
static u16 ticks(void){return VsyncTicks();}
static void save(void){
    u8 h[12]={'U','Z','D','G',2,0};
    memcpy(h+6,&head,2);memcpy(h+8,&count,2);h[10]=h[6]^h[7]^h[8]^h[9];h[11]=~h[10];
    SpiRamWriteFrom(1,DIAG_BASE,h,sizeof(h));
}
void DiagInit(u8 fresh){
    u8 h[12];enabled=0;head=count=0;
    if(fresh){if(!SerialDumpRamInit())return;enabled=1;save();return;}
    SpiRamReadInto(1,DIAG_BASE,h,sizeof(h));
    if(memcmp_P(h,PSTR("UZDG\2"),5)||h[10]!=(u8)(h[6]^h[7]^h[8]^h[9])||(u8)(h[10]^h[11])!=255)return;
    memcpy(&head,h+6,2);memcpy(&count,h+8,2);
    enabled=head<DIAG_CAPACITY&&count<=DIAG_CAPACITY;
}
void DiagRecord(u8 kind,u8 id,u8 result,u16 value){
    if(!enabled)return;
    u16 t=ticks();u8 r[8];memcpy(r,&t,2);r[2]=kind;r[3]=id;r[4]=result;memcpy(r+5,&value,2);r[7]=0;for(u8 n=0;n<7;n++)r[7]^=r[n];
    SpiRamWriteFrom(1,DIAG_BASE+16+head*8,r,sizeof(r));
    head=(head+1)%DIAG_CAPACITY;if(count<DIAG_CAPACITY)count++;save();
}
u16 DiagCount(void){return enabled?count:0;}
u8 DiagRead(u16 index,u8* record){
    if(!enabled||index>=count)return 0;
    u16 slot=(head+DIAG_CAPACITY-count+index)%DIAG_CAPACITY;
    SpiRamReadInto(1,DIAG_BASE+16+slot*8,record,8);u8 c=0;for(u8 n=0;n<8;n++)c^=record[n];return !c;
}
/* Allowlisted command classes only. Never retain command arguments or RX text. */
u8 DiagCommand(const char* cmd,u8 flash){
    static const char names[] PROGMEM="AT\0AT+CIFSR\0AT+CIPSTATUS\0AT+CIPSEND\0AT+RST\0AT+GMR\0AT+CIPSTART\0AT+UNDIAG?\0AT+UZFW?\0";
    PGM_P p=names;
    for(u8 id=1;id<=9;id++){
        u8 n=0,c;
        while((c=pgm_read_byte(p+n))&&(flash?pgm_read_byte(cmd+n):(u8)cmd[n])==c)n++;
        u8 next=flash?pgm_read_byte(cmd+n):(u8)cmd[n];
        if(!pgm_read_byte(p+n)&&(!next||next=='='))return id;
        while(pgm_read_byte(p++)){}
    }
    return 0;
}
void DiagAtResult(const char* cmd,u8 flash,u8 result,u16 rx){DiagRecord(DIAG_AT,DiagCommand(cmd,flash),result,rx);}

void DiagModeChanged(u8 mode){DiagRecord(DIAG_START,6,mode,0);}

void DiagFlashDetected(u8 layout){DiagRecord(DIAG_START,9,layout,0);}
void DiagWifiSnapshot(const char* ip){
 u8 octets[4];
 for(u8 i=0;i<4;i++){
  u16 n=0;u8 count=0;
  while(*ip>='0'&&*ip<='9'){n=n*10+*ip++-'0';if(++count>3||n>255)return;}
  if(!count||(i<3?*ip++!='.':*ip!=0))return;
  octets[i]=n;
 }
 DiagRecord(DIAG_START,7,0,(u16)octets[0]|(u16)octets[1]<<8);
 DiagRecord(DIAG_START,8,0,(u16)octets[2]|(u16)octets[3]<<8);
}

static u8 cert_diag_xor(const u8* p){
 u8 c=0;
 for(u8 i=0;i<sizeof(CertDiagSnap)-1u;i++) c^=p[i];
 return c;
}
void __attribute__((noinline)) CertDiagSave(const CertDiagSnap* snap){
 if(!snap||!SerialDumpRamInit())return;
 CertDiagSnap copy=*snap;
 copy.magic=CERT_DIAG_MAGIC;
 copy.chk=cert_diag_xor((const u8*)&copy);
 SpiRamWriteFrom(1,CERT_DIAG_BASE,&copy,sizeof(copy));
}
u8 __attribute__((noinline)) CertDiagLoad(CertDiagSnap* snap){
 if(!snap)return 0;
 CertDiagSnap copy;
 SpiRamReadInto(1,CERT_DIAG_BASE,&copy,sizeof(copy));
 if(copy.magic!=CERT_DIAG_MAGIC||copy.chk!=cert_diag_xor((const u8*)&copy))return 0;
 *snap=copy;
 return 1;
}
