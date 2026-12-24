#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_app_update.h"
#include "esp_rom.h"
#include "platform_sd.h"
#include "esp_extras.h"

static u8 *file,*flash,*before;
static u32 file_size,pos,base,target,app_size,app_offset,build,id;
static u8 profile;
static unsigned begins,packets;
static u8 read_fail,begin_fail,data_fail;
static const char* uart_reply;static unsigned uart_pos,uart_size,uart_limit,uart_budget;
void EspUartFlushRx(void){uart_pos=0;uart_budget=uart_limit;}
void EspUartPut(u8 c){(void)c;}
void EspUartWrite_P(PGM_P text){assert(!strcmp(text,"AT+UNDIAG?\r\n"));}
s16 EspUartGet(void){
    if(!uart_reply || (uart_size?uart_pos>=uart_size:!uart_reply[uart_pos]))return -1;
    if(uart_limit && !uart_budget)return -1;
    if(uart_limit)uart_budget--;
    return (u8)uart_reply[uart_pos++];
}
void WaitVsync(int n){(void)n;uart_budget=uart_limit;}
static u32 le32(const u8*p){return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
static void put32(u8*p,u32 n){for(u8 i=0;i<4;i++){p[i]=n;n>>=8;}}
u8 EspRomFlashId(u32*out){*out=id;return 1;}
u8 EspRomReadBootWord(u32 address,u32*out){
    assert((address>=0x8000 && address<0x8c00) || address==0x9000 || address==0x901c || address==0xa000 || address==0xa01c);
    if(read_fail)return 0;
    *out=le32(flash+address);return 1;
}
/* UN_TOOL.UZE: the extras sector at ESP_EXTRAS_OFFSET, the app at app_offset.
 * The test file holds the 512-byte sector followed by the app bytes. */
u8 EspSdOpen(const char*name){assert(!strcmp(name,ESP_FW_UZE_PATH));pos=0;return 1;}
u8 EspSdSeek(u32 n){pos=n;return 1;}
u16 EspSdRead(void*out,u16 n){
    u32 at;unsigned long long end=(unsigned long long)pos+n; /* 64-bit: stray offsets must not wrap */
    if(pos>=ESP_EXTRAS_OFFSET && end<=ESP_EXTRAS_OFFSET+512ULL)at=pos-ESP_EXTRAS_OFFSET;
    else if(pos>=app_offset && end<=(unsigned long long)app_offset+file_size-512)at=512+pos-app_offset;
    else return 0;
    memcpy(out,file+at,n);pos+=n;return n;
}
u8 EspFlashBegin(u32 address,u32 n){
    assert(address>=target && address<target+app_size && !(address&4095));
    assert(n && n<=4096);begins++;
    if(begin_fail)return 0;
    base=address;memset(flash+base,255,(n+4095)&~4095UL);return 1;
}
u8 EspFlashBlockFromSd(u32 offset,u16 n,u16 seq,u8*block){
    packets++;assert(n && n<=1024);
    assert(offset==app_offset+base-target+(u32)seq*1024);
    if(data_fail)return 0;
    assert(EspSdSeek(offset) && EspSdRead(block,n)==n);
    memcpy(flash+base+(u32)seq*1024,block,n);return 1;
}
static u32 checksum(u32 initial,const u8*p,u16 n){while(n--)initial=EspCrc32Byte(initial,*p++);return ~initial;}
static void reset(void){memcpy(flash,before,4*1024*1024);begins=packets=read_fail=begin_fail=data_fail=0;
    target=id!=0x1440ef && le32(before+0x9000)==2?0x110000:0x10000;}
static void selector(u32 seq,u8 bank){
    u8 *p=flash+(bank?0xa000:0x9000);put32(p,seq);put32(p+28,checksum(0,p,4));
}
static void success(void){
    u8 block[1024];assert(EspAppUpdateFromBundle(0,block)==0 && begins && packets);
    assert(!memcmp(flash+target,file+512,app_size));
    u32 end=target+((app_size+4095)&~4095UL);
    assert(!memcmp(flash,before,target));
    assert(!memcmp(flash+end,before+end,4*1024*1024-end));
}
int main(int argc,char**argv){
    assert(argc==5);profile=(u8)atoi(argv[3]);app_offset=(u32)strtoul(argv[4],0,10);FILE*f=fopen(argv[1],"rb");assert(f);fseek(f,0,SEEK_END);file_size=ftell(f);rewind(f);
    file=malloc(file_size);flash=malloc(4*1024*1024);before=malloc(4*1024*1024);assert(file&&flash&&before);
    assert(fread(file,1,file_size,f)==file_size);fclose(f);
    u8 field=profile==2?EX_FW2M_BUILD:EX_FW1M_BUILD;build=le32(file+field);app_size=le32(file+field+8);
    assert(le32(file+field+4)==app_offset && app_size==file_size-512);
    id=profile==1?0x1440ef:0x1540ef;
    memset(before,0xa5,4*1024*1024);memset(before+0x9000,255,32);memset(before+0xa000,255,32);
    f=fopen(argv[2],"rb");assert(f);assert(fread(before+0x8000,1,3072,f)==3072);fclose(f);
    reset();success();
    char diagnostic[65]="+UNDIAG:0,";
    memset(diagnostic+10,'0',48);
    const char hex[]="0123456789abcdef";
    for(u8 i=0;i<4;i++){diagnostic[10+2*i]=hex[file[field+i]>>4];diagnostic[11+2*i]=hex[file[field+i]&15];}
    strcpy(diagnostic+58,"\r\nOK\r\n");
    uart_reply=diagnostic;
    assert(EspFirmwareBuild()==build);
    assert(EspAppUpdateVerifyBuild());
    /* Actual bench failure: a binary !M beacon preceded page0. Include
     * every page, page10's longer header, fragmented reads and a beacon
     * before OK. Embedded NULs must not truncate or hide the identity. */
    char stream[1600];unsigned used=0;
    memcpy(stream+used,"!M\0\0",4);used+=4;
    memcpy(stream+used,diagnostic,60);used+=60;
    for(unsigned page=1;page<=10;page++){
        used+=(unsigned)sprintf(stream+used,"+UNDIAG:%u,",page);
        memset(stream+used,'0',48);used+=48;
        memcpy(stream+used,"\r\n",2);used+=2;
    }
    memcpy(stream+used,"!M\0\0OK\r\n",8);used+=8;
    uart_reply=stream;uart_size=used;uart_limit=16;
    assert(EspFirmwareBuild()==build && uart_pos==uart_size);
    /* Every possible binary beacon sequence, especially CR/LF, must remain
     * outside text framing both before page0 and before terminal OK. */
    for(unsigned sequence=0;sequence<65536u;sequence++){
        memcpy(stream,"!M",2);stream[2]=(char)sequence;stream[3]=(char)(sequence>>8);
        memcpy(stream+4,diagnostic,60);memcpy(stream+64,stream,4);
        memcpy(stream+68,"OK\r\n",4);uart_size=72;
        assert(EspFirmwareBuild()==build && uart_pos==uart_size);
    }
    /* A long unsolicited prefix cannot exhaust the fixed line buffer. */
    memset(stream,'x',200);memcpy(stream+200,diagnostic,64);
    uart_size=264;assert(EspFirmwareBuild()==build);
    memcpy(stream,"OK\r\nERROR\r\n",11);memcpy(stream+11,diagnostic,64);
    uart_size=75;assert(EspFirmwareBuild()==build);
    uart_size=uart_limit=0;uart_reply=diagnostic;
    diagnostic[57]='z';assert(!EspFirmwareBuild());diagnostic[57]='0';
    diagnostic[10]^=1;
    assert(!EspAppUpdateVerifyBuild());
    diagnostic[10]^=1;diagnostic[60]=0;
    assert(!EspAppUpdateVerifyBuild());
    uart_reply="ERROR\r\n";assert(!EspFirmwareBuild());
    uart_reply="+UNDIAG:0,zzzzzzzz0000000000000000000000000000000000000000\r\nOK\r\n";
    assert(!EspFirmwareBuild());
    if(id!=0x1440ef){
        reset();selector(2,0);selector(1,1);memcpy(before+0x9000,flash+0x9000,32);memcpy(before+0xa000,flash+0xa000,32);
        target=0x110000;success();
    }
    u8 block[1024];
    /* Damaged extras sector, app CRC, app bytes or a short bundle: no write. */
    reset();file[0]^=1;assert(EspAppUpdateFromBundle(0,block)==2 && !begins);file[0]^=1;
    reset();file[field+8]^=1;assert(EspAppUpdateFromBundle(0,block)==2 && !begins);file[field+8]^=1;
    reset();file[file_size-1]^=1;assert(EspAppUpdateFromBundle(0,block)==2 && !begins);file[file_size-1]^=1;
    reset();file_size--;assert(EspAppUpdateFromBundle(0,block)==2 && !begins);file_size++;
    /* A bundle without a build for this flash size is refused. */
    {u8 saved[4];memcpy(saved,file+field,4);memset(file+field,255,4);u32 c=0xffffffffUL;for(u16 i=0;i<508;i++)c=EspCrc32Byte(c,file[i]);u8 old[4];memcpy(old,file+508,4);put32(file+508,~c);
     reset();assert(EspAppUpdateFromBundle(0,block)==2 && !begins);memcpy(file+field,saved,4);memcpy(file+508,old,4);}
    reset();flash[0x8000]^=1;assert(EspAppUpdateFromBundle(0,block)==4 && !begins);
    reset();read_fail=1;assert(EspAppUpdateFromBundle(0,block)==3 && !begins);
    reset();memset(flash+0x9000,0,32);memset(flash+0xa000,0,32);assert(EspAppUpdateFromBundle(0,block)==5 && !begins);
    reset();begin_fail=1;assert(EspAppUpdateFromBundle(0,block)==6 && begins==3 && !packets);
    reset();data_fail=1;assert(EspAppUpdateFromBundle(0,block)==7 && packets==3);
    reset();id=0x1340ef;assert(EspAppUpdateFromBundle(0,block)==1 && !begins);
    assert(EspAppUpdateFromBundle(0,0)==1);
    puts("PASS: application-only update, exact layout/CRC gates, OTA slot selection, protected-region canaries and failure bounds");
    free(file);free(flash);free(before);return 0;
}
/* The flash reader never answers MEM_BEGIN: the update falls back to ROM. */
void EspRomSend(u8 c,const u8* a,u16 al,const u8* b,u16 bl,u8 k){(void)c;(void)a;(void)al;(void)b;(void)bl;(void)k;}
u8 EspRomWait(u8 c,u16 f){(void)c;(void)f;return 0;}
u8 EspRomFrame(u8* d,u16 m,u16* n,u16 f){(void)d;(void)m;(void)n;(void)f;return 0;}
u8 EspRomReadReg(u32 a,u32* v){(void)a;(void)v;return 0;}
u8 EspRomChecksum(const u8* d,u16 n){u8 c=0xef;while(n--)c^=*d++;return c;}
u8 EspBootFlashQuiet(void){return 1;}
void EspRomStubMode(u8 on){assert(!on);}
u8 EspRomStubActive(void){return 0;}
void EspUartReopen(u32 b){(void)b;assert(0);}
u8 EspFlashSync(void){return 1;}
u8 EspStubFlashBegin(u32 a,u32 s){(void)a;(void)s;assert(0);return 0;}
