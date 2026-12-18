#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <uzebox.h>
#include "../RomUpdater.h"
#include "../Radio.h"
#include "../Network.h"
#include "petitfatfs/pff.h"

#define BANK_BYTES 65536u
#define IMAGE_BYTES 61952u
#define JOURNAL_BYTES 512u
#define LARGE_BYTES 8514048u
static uint8_t large_target[LARGE_BYTES];
static uint8_t large_image[LARGE_BYTES];
static uint16_t frame;
static int write_open;
u16 GetVsyncCounter(void){ return frame; }
void Uzenet_Update(void){ assert(!write_open); }

static uint8_t spiram[2][BANK_BYTES];
static uint8_t seq_bank;
static uint16_t seq_addr;

static uint8_t target_image[IMAGE_BYTES];
static uint8_t recovery_image[IMAGE_BYTES];
static uint8_t journal_image[JOURNAL_BYTES];
static uint32_t sd_pos;
static uint32_t active_size;
static uint8_t *active_data;
static const char *active_name;
static FATFS *mounted_fs;
static u8 boot_available;
static unsigned boot_requests;
u8 RomBoot_Available(void){ return boot_available; }
u8 RomBoot_Start(u32 cluster,u8 *sector){ assert(cluster==42 && !memcmp(sector,"UZEBOX",6)); boot_requests++; return 0; }
static int fail_target_write_after = -1;
static uint32_t target_bytes_written;

static int net_ready=1;
static uint8_t last_tid,last_len,last_tx[80];
static unsigned radio_suspend_count,radio_init_count,radio_favorites_count;
static u8 radio_scratch[64];
volatile u8 mix_buf[524];
unsigned char sound_enabled=1;
volatile u16 uzenet_state; volatile u8 uzenet_step,uzenet_error;
const char UN_ROM_IDENTIFIER[]="UZESPY00";

u8 SpiRamReadU8(u8 b,u16 a){assert(!write_open);return spiram[b&1u][a];}
void SpiRamWriteU8(u8 b,u16 a,u8 v){assert(!write_open);spiram[b&1u][a]=v;}
void SpiRamReadInto(u8 b,u16 a,void*d,u16 n){assert(!write_open);memcpy(d,&spiram[b&1u][a],n);}
void SpiRamWriteFrom(u8 b,u16 a,void*s,u16 n){assert(!write_open);memcpy(&spiram[b&1u][a],s,n);}
void SpiRamSeqReadStart(u8 b,u16 a){seq_bank=b&1u;seq_addr=a;} u8 SpiRamSeqReadU8(void){return spiram[seq_bank][seq_addr++];} void SpiRamSeqReadEnd(void){}
void SpiRamSeqWriteStart(u8 b,u16 a){seq_bank=b&1u;seq_addr=a;} void SpiRamSeqWriteU8(u8 v){spiram[seq_bank][seq_addr++]=v;} void SpiRamSeqWriteEnd(void){}

u8 Uzenet_IsNetReady(void){return (u8)net_ready;}
u8 Uzenet_TxIdle(void){return 1;}
void Uzenet_WaitVsyncPump(void){}
u8 Uzenet_TrySendTunnelFrame(u8 tid,const void*src,u8 len){last_tid=tid;last_len=len;memcpy(last_tx,src,len);return 1;}
void Uzenet_SendTunnelFrame(u8 tid,const void*src,u8 len){(void)Uzenet_TrySendTunnelFrame(tid,src,len);}
void Radio_Stop(void){}
u8 Radio_SuspendForUpdater(void){radio_suspend_count++;return 1;}
u8 *Radio_GetScratch(void){return radio_scratch;}
void Radio_Init(u8 banks){assert(banks==2);radio_init_count++;}
void Radio_RequestFavorites(void){radio_favorites_count++;}
void Radio_Tick(void){} void Radio_ServiceAudio(void){} void Radio_OnTunnelFrameSpi(u16 a,u8 b){(void)a;(void)b;}
u8 Radio_Available(void){return 1;} u8 Radio_IsPlaying(void){return 0;} u8 Radio_IsPaused(void){return 0;}
u8 Radio_ListMode(void){return 0;} u8 Radio_ListCount(void){return 0;} u8 Radio_Selected(void){return 0;}
u16 Radio_BufferedSamples(void){return 0;} u16 Radio_Underruns(void){return 0;} u16 Radio_Drops(void){return 0;}
void Radio_SearchFromSpi(u8 a,u16 b,u8 c){(void)a;(void)b;(void)c;} void Radio_MoveSelection(s8 x){(void)x;}
void Radio_ToggleList(void){} void Radio_ActivateSelection(void){} void Radio_TogglePause(void){}
void Radio_CopyStatus(char*a,u8 b){if(b)*a=0;} void Radio_CopyMetadata(char*a,u8 b){if(b)*a=0;} void Radio_CopyCurrent(char*a,u8 b){if(b)*a=0;} void Radio_CopyEntry(u8 i,char*a,u8 b){(void)i;if(b)*a=0;}

static int select_file(const char *path){
    if(strcmp(path,"UN_TOOL.UZE")==0){active_data=large_target;active_size=LARGE_BYTES;active_name="UN_TOOL.UZE";return 1;}
    if(strcmp(path,"UZESPY.UZE")==0){active_data=target_image;active_size=IMAGE_BYTES;active_name="UZESPY.UZE";return 1;}
    if(strcmp(path,"UZRECOVR.UZE")==0){active_data=recovery_image;active_size=IMAGE_BYTES;active_name="UZRECOVR.UZE";return 1;}
    if(strcmp(path,"UZUPD.JRN")==0){active_data=journal_image;active_size=JOURNAL_BYTES;active_name="UZUPD.JRN";return 1;}
    active_data=NULL;active_size=0;active_name=NULL;return 0;
}

FRESULT pf_mount(FATFS *fs){mounted_fs=fs;return FR_OK;}
FRESULT pf_open(const char *path){
    assert(!write_open);
    if(!select_file(path)) return FR_NO_FILE;
    sd_pos=0; if(mounted_fs){ mounted_fs->fsize=active_size; mounted_fs->org_clust=42; } return FR_OK;
}
FRESULT pf_read(void *buf,UINT n,UINT *br){
    if(!active_data || sd_pos+(uint32_t)n>active_size){*br=0;return 1;}
    memcpy(buf,active_data+sd_pos,n);sd_pos+=n;*br=n;return FR_OK;
}
FRESULT pf_write(const void *buf,UINT n,UINT *bw){
    if(n==0){
        if(write_open){ unsigned tail=512u-(sd_pos%512u); if(tail<=active_size-sd_pos) memset(active_data+sd_pos,0,tail); }
        write_open=0;*bw=0;return FR_OK;
    }
    if(!active_data || sd_pos+(uint32_t)n>active_size){*bw=0;return 1;}
    if(active_name && strcmp(active_name,"UZESPY.UZE")==0 && fail_target_write_after>=0){
        if(target_bytes_written >= (uint32_t)fail_target_write_after){*bw=0;return 1;}
        if(target_bytes_written + n > (uint32_t)fail_target_write_after){*bw=0;return 1;}
        target_bytes_written += n;
    }
    assert(write_open || sd_pos%512u==0);
    memcpy(active_data+sd_pos,buf,n);sd_pos+=n;write_open=(sd_pos%512u)!=0;*bw=n;return FR_OK;
}
FRESULT pf_lseek(DWORD ofs){if(!active_data || ofs>active_size)return 1;sd_pos=ofs;return FR_OK;}

static uint32_t crc32(const uint8_t *p,size_t n){uint32_t c=0xffffffffu;while(n--){c^=*p++;for(unsigned b=0;b<8;b++)c=(c>>1)^(0xedb88320u & (uint32_t)-(int32_t)(c&1u));}return c^0xffffffffu;}
static void put32(uint8_t*p,uint32_t v){p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24;}
static uint32_t get32(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void netframe(uint16_t at,const uint8_t*p,uint8_t n){assert(!write_open);memcpy(&spiram[0][at],p,n);RomUpdater_OnTunnelFrameSpi(at,n);}

static void entry(const uint8_t *image, uint32_t size, uint32_t build, const char *fn){
    RomUpdater_Refresh();
    uint32_t expected=crc32(image,size);
    const char *label="UzeSpy release";
    uint8_t e[80]={0}; size_t p=0;
    e[p++]='E'; e[p++]=0; e[p++]=0; e[p++]=1; memcpy(e+p,"UZESPY00",8); p+=8;
    put32(e+p,build); p+=4; put32(e+p,size); p+=4; put32(e+p,expected); p+=4;
    e[p++]=(uint8_t)strlen(fn); e[p++]=(uint8_t)strlen(label);
    memcpy(e+p,fn,strlen(fn)); p+=strlen(fn); memcpy(e+p,label,strlen(label)); p+=strlen(label);
    netframe(0x1200,e,(uint8_t)p);
    {uint8_t end[3]={'L',1,0}; netframe(0x1200,end,3);}
}

static void feed_entry(const uint8_t *image,uint32_t build){entry(image,IMAGE_BYTES,build,"UZESPY.UZE");}

static void start_download(uint32_t build){
    RomUpdater_ActivateSelection();
    assert(RomUpdater_OwnsBank1());
    assert(sound_enabled==0);

    assert(last_tid==US_TUNNEL_ROMS && last_len==25 && last_tx[0]==0x03);
    assert(memcmp(last_tx+1,"UZESPY00",8)==0);
    assert(get32(last_tx+9)==build);
    assert(get32(last_tx+13)==0 && get32(last_tx+17)==65536 && get32(last_tx+21)==0);
}

static void feed_range(const uint8_t *image,uint32_t size,uint32_t begin,uint32_t end,int corrupt_byte){
    for(uint32_t off=begin; off<end;){
        uint8_t n=(size-off>64u?64u:(uint8_t)(size-off));
        uint8_t d[70]; d[0]='D'; put32(d+1,off); d[5]=n; memcpy(d+6,image+off,n);
        if(corrupt_byte>=0 && (uint32_t)corrupt_byte>=off && (uint32_t)corrupt_byte<off+n)
            d[6u+(uint32_t)corrupt_byte-off]^=0x5a;
        netframe(0x1200,d,n+6u); RomUpdater_Tick(); off+=n;
        if(size>IMAGE_BYTES && off<size && off%65536u==0u){
            uint8_t w[5]={'W'};put32(w+1,off);netframe(0x1200,w,sizeof(w));
            for(unsigned j=0;j<128u;j++) RomUpdater_Tick();
            assert(last_len==25 && get32(last_tx+13)==off && get32(last_tx+17)==65536u);
        }
    }
}
static void finish_download(uint32_t size,uint32_t crc){
    uint8_t z[9]={'Z'}; put32(z+1,size); put32(z+5,crc); netframe(0x1200,z,sizeof(z));
    for(unsigned i=0;i<18000 && RomUpdater_OwnsBank1();i++) RomUpdater_Tick();
}
static void feed_download(const uint8_t *image,uint32_t crc,int corrupt_byte){
    feed_range(image,IMAGE_BYTES,0,IMAGE_BYTES,corrupt_byte); finish_download(IMAGE_BYTES,crc);
}

static int journal_active(void){return memcmp(journal_image,"UZJRN1",6)==0;}
static int all_zero(const uint8_t *p,size_t n){while(n--) if(*p++) return 0; return 1;}

int main(void){
    uint8_t image[IMAGE_BYTES];
    uint8_t old_target[IMAGE_BYTES];
    char text[64];
    const uint32_t build=7u;

    memset(spiram,0,sizeof(spiram));
    memset(target_image,0x11,sizeof(target_image)); memcpy(target_image,"UZEBOX",6);
    memcpy(old_target,target_image,sizeof(old_target));
    memset(recovery_image,0x22,sizeof(recovery_image)); memcpy(recovery_image,"UZEBOX",6);
    memset(journal_image,0,sizeof(journal_image));
    memset(image,0xff,sizeof(image)); memcpy(image,"UZEBOX",6); put32(image+8,12345);
    for(unsigned i=512;i<512+12345;i++) image[i]=(uint8_t)(i*17u+3u);
    const uint32_t expected=crc32(image,sizeof(image));

    RomUpdater_Init(2); assert(RomUpdater_Available()); assert(!RomUpdater_OwnsBank1());
    assert(RomUpdater_RecoverPending()==0);

    assert(RomUpdater_CheckSelf(1u));
    assert(last_tid==5 && (last_len==13 || last_len==21) && last_tx[0]==0x01);
    assert(memcmp(last_tx+1,"UZESPY00",8)==0 && get32(last_tx+9)==1u);
    { uint8_t c[6]={'C',2,2,0,0,0}; netframe(0x1200,c,sizeof(c)); }
    RomUpdater_CopyStatus(text,sizeof(text)); assert(strstr(text,"UPDATE AVAILABLE")!=NULL);

    RomUpdater_Refresh();
    assert(last_tid==5 && last_len==1 && last_tx[0]==0x02);
    feed_entry(image,build); assert(RomUpdater_Count()==1);
    RomUpdater_CopyFilename(0,text,sizeof(text)); assert(strcmp(text,"UZESPY.UZE")==0);
    RomUpdater_CopyLabel(0,text,sizeof(text)); assert(strcmp(text,"UzeSpy release")==0);

    /* Bad transfer: target/recovery/journal must remain untouched. */
    start_download(build);
    feed_download(image,expected,4096);
    assert(!RomUpdater_OwnsBank1());
    assert(memcmp(target_image,old_target,sizeof(old_target))==0);
    assert(!journal_active());
    RomUpdater_CopyStatus(text,sizeof(text)); assert(strstr(text,"CRC FAILED")!=NULL);

    /* Good transfer: recovery is verified first, then target, then journal clears. */
    start_download(build);
    feed_download(image,expected,-1);
    assert(!RomUpdater_OwnsBank1()); assert(sound_enabled==1);
    assert(memcmp(target_image,image,sizeof(image))==0);
    assert(memcmp(recovery_image,image,sizeof(image))==0);
    assert(all_zero(journal_image,64));
    assert(RomUpdater_State(0)==US_ROM_STATE_CURRENT);
    RomUpdater_CopyStatus(text,sizeof(text)); assert(strstr(text,"UPDATED")!=NULL);

    /* Simulated power/write failure after commit point. Recovery copy and journal
     * must survive, and next boot must finish forward without the network. */
    memcpy(target_image,old_target,sizeof(target_image));
    memset(journal_image,0,sizeof(journal_image));
    fail_target_write_after=1024; target_bytes_written=0;
    start_download(build);
    feed_download(image,expected,-1);
    assert(!RomUpdater_OwnsBank1());
    assert(memcmp(recovery_image,image,sizeof(image))==0);
    assert(journal_active());
    assert(memcmp(target_image,image,sizeof(image))!=0);

    fail_target_write_after=-1; target_bytes_written=0;
    assert(RomUpdater_RecoverPending()==1);
    assert(memcmp(target_image,image,sizeof(image))==0);
    assert(all_zero(journal_image,64));
    RomUpdater_CopyStatus(text,sizeof(text)); assert(strstr(text,"RECOVERED")!=NULL);

    assert(radio_suspend_count>=4u && radio_init_count>=4u && radio_favorites_count>=4u);
    /* Old v1 journals still recover ordinary ROMs. */
    memcpy(target_image,old_target,IMAGE_BYTES);
    memset(journal_image,0,512); memcpy(journal_image,"UZJRN1",6);
    journal_image[6]=journal_image[7]=1; memcpy(journal_image+8,"UZESPY.UZE",11);
    memcpy(journal_image+21,"UZESPY00",8); put32(journal_image+29,7);
    put32(journal_image+33,expected); journal_image[37]=(uint8_t)IMAGE_BYTES; journal_image[38]=IMAGE_BYTES>>8;
    put32(journal_image+39,crc32(journal_image+6,33));
    assert(RomUpdater_RecoverPending()); assert(!journal_active());
    assert(!memcmp(target_image,image,IMAGE_BYTES));

    /* Full-size UNTool, crossing 64 KiB repeatedly. No second large SD slot.
     * Power loss preserves the immutable intent and restarts the PINNED build. */
    for(uint32_t i=0;i<LARGE_BYTES;i++) large_image[i]=(uint8_t)(i ^ (i>>8) ^ (i>>16));
    uint32_t large_crc=crc32(large_image,LARGE_BYTES);
    entry(large_image,LARGE_BYTES,19,"UN_TOOL.UZE"); start_download(19);
    assert(journal_active() && get32(journal_image+37)==LARGE_BYTES);
    assert(get32(journal_image+41)==0); /* durable restart point stays zero */
    feed_range(large_image,LARGE_BYTES,0,131072,-1);
    assert(!memcmp(large_target,large_image,131072));
    uint8_t saved_journal[64]; memcpy(saved_journal,journal_image,64);
    RomUpdater_Init(2); assert(RomUpdater_RecoverPending());
    entry(large_image,LARGE_BYTES,20,"UN_TOOL.UZE"); /* catalog advanced */
    start_download(19); assert(!memcmp(saved_journal,journal_image,64));
    feed_range(large_image,LARGE_BYTES,0,LARGE_BYTES,-1); finish_download(LARGE_BYTES,large_crc);
    assert(!RomUpdater_OwnsBank1() && !journal_active());
    assert(!memcmp(large_target,large_image,LARGE_BYTES));
    assert(!memcmp(recovery_image,image,IMAGE_BYTES));

    /* Corrupt large stream retains recovery intent; retry replaces all bytes. */
    entry(large_image,LARGE_BYTES,21,"UN_TOOL.UZE"); start_download(21);
    feed_range(large_image,LARGE_BYTES,0,LARGE_BYTES,70000); finish_download(LARGE_BYTES,large_crc);
    assert(journal_active() && !RomUpdater_OwnsBank1());
    start_download(21); net_ready=0; RomUpdater_Tick(); net_ready=1;
    assert(journal_active() && !RomUpdater_OwnsBank1());
    start_download(21); frame+=1801; RomUpdater_Tick();
    assert(journal_active() && !RomUpdater_OwnsBank1());
    start_download(21);
    feed_range(large_image,LARGE_BYTES,0,LARGE_BYTES,-1); finish_download(LARGE_BYTES,large_crc);
    assert(!journal_active() && !memcmp(large_target,large_image,LARGE_BYTES));
    /* Launch only a completed official catalog target, with full-file CRC. */
    RomUpdater_Init(2); memcpy(target_image,image,IMAGE_BYTES);
    entry(image,IMAGE_BYTES,build,"UZESPY.UZE");
    assert(RomUpdater_CatalogReady() && RomUpdater_FindRom("UZESPY00")==0);
    assert(RomUpdater_FindRom("UNKNOWN0")==65535u);
    boot_available=0; RomUpdater_LaunchSelection(); assert(!boot_requests);
    RomUpdater_CopyStatus(text,sizeof(text)); assert(strstr(text,"BOOTLIB"));
    boot_available=1; target_image[700]^=1;
    RomUpdater_LaunchSelection(); assert(!boot_requests && !RomUpdater_OwnsBank1());
    RomUpdater_CopyStatus(text,sizeof(text)); assert(strstr(text,"DIFFERS"));
    target_image[700]^=1;
    RomUpdater_LaunchRom("UZESPY00"); assert(boot_requests==1);
    assert(!write_open && !journal_active() && !RomUpdater_OwnsBank1());
    image[0]=0; memcpy(target_image,image,IMAGE_BYTES);
    entry(image,IMAGE_BYTES,build,"UZESPY.UZE");
    RomUpdater_LaunchSelection(); assert(boot_requests==1);
    RomUpdater_CopyStatus(text,sizeof(text)); assert(strstr(text,"HEADER"));
    image[0]='U'; entry(image,IMAGE_BYTES,build,"MISSING.UZE");
    RomUpdater_LaunchSelection(); assert(boot_requests==1);
    RomUpdater_CopyStatus(text,sizeof(text)); assert(strstr(text,"MISSING"));

    /* The current server uses 16-bit indices and up to 512 official ROMs. */
    RomUpdater_Refresh();
    for(unsigned i=0;i<512;i++){
        uint8_t e[42]={0}; char id[9]; snprintf(id,sizeof(id),"G%07u",i);
        e[0]='E'; e[1]=(uint8_t)i; e[2]=(uint8_t)(i>>8); e[3]=1;
        memcpy(e+4,id,8); put32(e+12,1); put32(e+16,i==511 ? 33554432u : IMAGE_BYTES);
        put32(e+20,expected); e[24]=8; e[25]=8;
        memcpy(e+26,"GAME.UZE",8); memcpy(e+34,id,8); netframe(0x1200,e,sizeof(e));
    }
    assert(RomUpdater_Count()==512 && !RomUpdater_CatalogReady());
    {const uint8_t end[3]={'L',0,2}; netframe(0x1200,end,3);}
    assert(RomUpdater_CatalogReady() && RomUpdater_FindRom("G0000511")==511);
    for(unsigned i=0;i<512;i++) RomUpdater_MoveSelection(1);
    assert(RomUpdater_Selected()==511);
    RomUpdater_CopyFilename(511,text,sizeof(text)); assert(!strcmp(text,"GAME.UZE"));
    RomUpdater_Refresh(); {const uint8_t bad_end[3]={'L',2,0}; netframe(0x1200,bad_end,3);}
    assert(!RomUpdater_CatalogReady());
    puts("PASS: V2 catalog, ordinary/v1 recovery, 8,514,048-byte streaming, restart, CRC and timeout recovery; SPI/SD exclusion; 512-entry official catalog and boot launch guards");
    return 0;
}
