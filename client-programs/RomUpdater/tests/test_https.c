/* Run the real updater against a byte-level ESP-AT/HTTP simulator. */
#define main updater_regressions
#include "test_rom_updater.c"
#undef main
#include "../Source.h"
#include "../Manifest.h"
#include <stdlib.h>
volatile uint8_t DDRA,PORTA,DDRD,PORTD;
static char tx[600],reply_bytes[256],request[524];
static size_t tx_n,rx_n,rx_at,want_request,request_n;
static unsigned char http[66000];
static size_t http_n,http_at;
static unsigned bad_status,bad_range,bad_crc;
static const uint8_t *served;
static uint32_t served_size;
static char manifest[33000];
static size_t manifest_bytes;
void WaitVsync(int n){frame+=n;}
static void response(const char *s){rx_n=strlen(s);rx_at=0;memcpy(reply_bytes,s,rx_n);}
static void make_http(void){
    request[request_n]=0;http_at=0;
    char *range=strstr(request,"Range: bytes=");
    if(!range){
        http_n=sprintf((char *)http,"HTTP/1.1 200 OK\r\nContent-Length: %zu\r\n\r\n",manifest_bytes);
        memcpy(http+http_n,manifest,manifest_bytes);http_n+=manifest_bytes;
        return;
    }
    unsigned long start,end;
    assert(sscanf(range,"Range: bytes=%lu-%lu",&start,&end)==2);
    assert(end>=start&&end<served_size&&end-start<65536);
    unsigned n=end-start+1;
    http_n=sprintf((char *)http,"HTTP/1.1 %u OK\r\nContent-Length: %u\r\nContent-Range: bytes %lu-%lu/%lu\r\n\r\n",
        bad_status?200:206,n,start+bad_range,end,(unsigned long)served_size);
    memcpy(http+http_n,served+start,n);if(bad_crc)http[http_n+n/2]^=1;http_n+=n;
}
void EspUartPut(u8 c){
    if(want_request){
        assert(request_n<sizeof(request)-1);request[request_n++]=c;
        if(request_n==want_request){want_request=0;make_http();response("SEND OK\r\n");}
        return;
    }
    assert(tx_n<sizeof(tx)-1);tx[tx_n++]=c;
    if(c!='\n')return;tx[tx_n]=0;
    assert(!strstr(tx,"SYSSTORE=1"));assert(!strstr(tx,"SAVETRANSLINK"));
    if(sscanf(tx,"AT+CIPSEND=%zu",&want_request)==1){request_n=0;response(">");}
    else if(strstr(tx,"AT+CIPRECVDATA=")){
        size_t n=http_n-http_at;if(n>128)n=128;
        rx_n=sprintf(reply_bytes,"+CIPRECVDATA:%zu,",n);rx_at=0;
        memcpy(reply_bytes+rx_n,http+http_at,n);rx_n+=n;http_at+=n;
        memcpy(reply_bytes+rx_n,"\r\nOK\r\n",6);rx_n+=6;
    }else response("OK\r\n");
    tx_n=0;
}
void EspUartWrite(const char *s){while(*s)EspUartPut(*s++);}
void EspUartWrite_P(const char *s){EspUartWrite(s);}
s16 EspUartGet(void){return rx_at<rx_n?(unsigned char)reply_bytes[rx_at++]:-1;}
void EspUartFlushRx(void){rx_at=rx_n;}
u8 EspUartDrain(u16 n){(void)n;return 1;}
void EspUartReopen(u32 n){(void)n;}
static void load_manifest(const uint8_t *image,uint32_t size,const char *name){
    snprintf(manifest,sizeof(manifest),"{\"format\":\"UZENET-ROM-MANIFEST\",\"format_version\":1,\"roms\":[{"
        "\"id\":\"TESTROM1\",\"build\":42,\"file_size\":%lu,\"file_name\":\"%s\","
        "\"title\":\"Test ROM\",\"crc32\":\"%08lx\",\"download_url\":\"game.uze\"}]}",
        (unsigned long)size,name,(unsigned long)crc32(image,size));
    manifest_bytes=strlen(manifest);
    served=image;served_size=size;
    RomUpdater_Init(2);RomUpdater_Refresh();
    const char base[]="https://example.org/roms/manifest.json";
    memcpy(spiram[0]+0xd000,base,sizeof(base));
    u8 request_catalog=2;assert(Https_Send(&request_catalog,1));Https_Tick();
    assert(RomUpdater_CatalogReady());assert(RomUpdater_Count()==1);
    assert(RomUpdater_Size(0)==size);
}
static void run_transfer(void){
    unsigned guard=0;RomUpdater_ActivateSelection();
    while(RomUpdater_OwnsBank1()){
        if(last_len){assert(Https_Send(last_tx,last_len));last_len=0;}
        Https_Tick();RomUpdater_Tick();assert(++guard<100000);
    }
}
int main(int argc,char **argv){
    updater_regressions();
    assert(Https_Init());
    assert(!strcmp((char *)spiram[0]+0xd000,"https://uzenet.us/api/roms/updater/catalog.rum"));
    config_content="https://example.org/custom.rum\n1\n";
    assert(Https_Init());assert(!strcmp((char *)spiram[0]+0xd000,"https://example.org/custom.rum"));
    config_content="invalid custom config";assert(!Https_Init());config_content=NULL;
    memset(journal_image,0,sizeof(journal_image));memset(target_image,0,IMAGE_BYTES);
    static uint8_t small[IMAGE_BYTES];for(unsigned i=0;i<IMAGE_BYTES;i++)small[i]=i*7;
    load_manifest(small,IMAGE_BYTES,"UZESPY.UZE");last_len=0;run_transfer();
    assert(!memcmp(target_image,small,IMAGE_BYTES));assert(!journal_active());
    memset(large_target,0,LARGE_BYTES);
    load_manifest(large_image,LARGE_BYTES,"UN_TOOL.UZE");last_len=0;run_transfer();
    assert(!memcmp(large_target,large_image,LARGE_BYTES));assert(!journal_active());
    /* A server ignoring ranges must not produce a misleading successful update. */
    bad_status=1;load_manifest(large_image,LARGE_BYTES,"UN_TOOL.UZE");last_len=0;run_transfer();
    assert(journal_active());assert(RomUpdater_State(0)!=US_ROM_STATE_CURRENT);bad_status=0;
    bad_range=1;last_len=0;run_transfer();assert(journal_active());bad_range=0;
    bad_crc=1;last_len=0;run_transfer();assert(journal_active());bad_crc=0;
    last_len=0;run_transfer();assert(!journal_active());
    /* Full 512-entry binary manifest through HTTP, including indices >255.
     * Last entry is a companion file, exactly ROM-sized: it must NOT overwrite
     * the recovery UZE, and must retain its raw-file journal across restart. */
    memset(manifest,0,sizeof(manifest));memcpy(manifest,"RUCAT3\0\0",8);
    manifest[8]=0;manifest[9]=2;manifest_bytes=10+512*64;
    for(unsigned i=0;i<512;i++){
        uint8_t *r=(uint8_t *)manifest+10+i*64;char id[9];snprintf(id,sizeof(id),"F%07u",i);
        memcpy(r,id,8);put32(r+8,42);put32(r+12,crc32(small,IMAGE_BYTES));put32(r+16,IMAGE_BYTES);r[20]=5;
        snprintf((char *)r+22,13,"F%07u.DAT",i);snprintf((char *)r+35,29,"File %u",i);
    }
    strcpy(manifest+10+511*64+22,"ASSET.DAT");
    RomUpdater_Init(2);RomUpdater_Refresh();
    served=small;served_size=IMAGE_BYTES;asset_size=IMAGE_BYTES;
    {u8 cmd=2;assert(Https_Send(&cmd,1));Https_Tick();}
    assert(RomUpdater_CatalogReady() && RomUpdater_Count()==512);
    char label[29];RomUpdater_CopyLabel(256,label,sizeof(label));assert(!strcmp(label,"File 256"));
    RomUpdater_CopyFilename(511,label,sizeof(label));assert(!strcmp(label,"ASSET.DAT"));
    RomUpdater_Select(511);assert(RomUpdater_Selected()==511);
    uint8_t recovery_before[IMAGE_BYTES];memcpy(recovery_before,recovery_image,IMAGE_BYTES);
    RomUpdater_ActivateSelection();assert(journal_active());
    net_ready=0;RomUpdater_Tick();net_ready=1;assert(!RomUpdater_OwnsBank1());
    RomUpdater_Init(2);assert(RomUpdater_RecoverPending());
    assert(journal_active());last_len=0;run_transfer();
    assert(!memcmp(asset_target,small,IMAGE_BYTES));assert(!journal_active());
    assert(!memcmp(recovery_before,recovery_image,IMAGE_BYTES));
    /* A short companion file with a partial final sector is preserved exactly. */
    manifest[8]=1;manifest[9]=0;manifest_bytes=74;
    strcpy(manifest+10+22,"ASSET.DAT");asset_size=3011;served_size=asset_size;
    put32((uint8_t *)manifest+10+12,crc32(small,asset_size));put32((uint8_t *)manifest+10+16,asset_size);
    RomUpdater_Init(2);RomUpdater_Refresh();
    {u8 cmd=2;assert(Https_Send(&cmd,1));Https_Tick();}
    last_len=0;run_transfer();assert(!memcmp(asset_target,small,asset_size));assert(!journal_active());
    /* A missing E packet must not leave stale catalog entries selectable. */
    RomUpdater_Refresh();
    uint8_t missing[40]={0};missing[0]='E';missing[1]=1;missing[3]=5;
    memcpy(missing+4,"MISSING1",8);put32(missing+12,1);put32(missing+16,10);
    missing[24]=9;missing[25]=1;memcpy(missing+26,"ASSET.DAT",9);missing[35]='A';
    netframe(0x1200,missing,36);uint8_t missing_end[3]={'L',2,0};netframe(0x1200,missing_end,3);
    assert(!RomUpdater_CatalogReady());
    /* Reject duplicate destinations and oversized catalogs without ready state. */
    manifest[8]=1;manifest[9]=2;
    RomUpdater_Refresh();memcpy(spiram[1],manifest,manifest_bytes);
    assert(!Manifest_Parse(manifest_bytes));assert(!RomUpdater_CatalogReady());
    /* Malformed JSON, duplicate fields, overflow, traversal filename, wrong schema. */
    const char *invalid[]={"{}","{\"format_version\":4294967296}","{\"roms\":[],\"roms\":[]}",
        "{\"format\":\"UZENET-ROM-MANIFEST\",\"format_version\":1,\"roms\":[]} trailing"};
    for(unsigned i=0;i<sizeof(invalid)/sizeof(*invalid);i++){
        RomUpdater_Refresh();memcpy(spiram[1]+MANIFEST_BASE,invalid[i],strlen(invalid[i]));
        assert(!Manifest_Parse(strlen(invalid[i])));assert(!RomUpdater_CatalogReady());
    }
    if(argc>1){
        FILE *f=fopen(argv[1],"rb");assert(f);
        manifest_bytes=fread(manifest,1,sizeof(manifest),f);assert(feof(f));fclose(f);
        RomUpdater_Init(2);RomUpdater_Refresh();
        u8 cmd=2;assert(Https_Send(&cmd,1));Https_Tick();
        assert(RomUpdater_CatalogReady());assert(RomUpdater_Count()==191);
    }
    puts("PASS: JSON/binary HTTPS; 512 entries; raw companion recovery; partial sectors; large Range transfers; corrupt/invalid response rejection");
    return 0;
}
