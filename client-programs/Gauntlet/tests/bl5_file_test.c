/* Exercise the production byte adapter over a synthetic fragmented BL5 FAT
 * backend. Fixed-address jump slots have the real resident API ABI. */
#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include "../bootfs.h"
uint8_t s240_lut[512],render_lines_count=1,first_render_line=36;
uint8_t s240_workspace[sizeof(FATFS)];
#define state (*(FATFS *)(void *)s240_workspace)
static uint8_t output[1026],fail_read,fail_next,bad_catalog,missing_bundle;
volatile uint8_t passed;volatile uint16_t failure;
uint8_t test_signature[6]={0xb0,0x07,0x10,0xad,0x50,6};
extern uint8_t BootFsAvailableTest(void);
extern void BootFsSpiSpeed(uint8_t sd);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
#include "reference/bootfs_support.c"
static void io_setup(uint8_t v){PORTA=v;DDRA=v^0x55;PORTD=v^0xaa;DDRD=~v;DDRB=v;}
static void check_support(void){
    for(uint16_t v=0;v<65535;++v){
        test_signature[4]=v>>8;test_signature[5]=v;
        CHECK(BootFsAvailableTest()==BootFsSignatureReference(test_signature));
    }
    test_signature[4]=test_signature[5]=255;CHECK(BootFsAvailableTest()==1);
    test_signature[4]=0x50;test_signature[5]=6;
    const uint8_t good[4]={0xb0,0x07,0x10,0xad};
    for(uint8_t i=0;i<4;++i)for(uint16_t v=0;v<256;++v){
        test_signature[i]=v;
        CHECK(BootFsAvailableTest()==BootFsSignatureReference(test_signature));
        test_signature[i]=good[i];
    }
    for(uint16_t initial=0;initial<256;++initial)for(uint16_t sd=0;sd<256;++sd){
        io_setup(initial);BootFsSpiSpeedReference(sd);
        uint8_t a=PORTA,da=DDRA,d=PORTD,dd=DDRD,db=DDRB,control=SPCR;
        io_setup(initial);BootFsSpiSpeed(sd);
        CHECK(a==PORTA && da==DDRA && d==PORTD && dd==DDRD && db==DDRB && control==SPCR && (SPSR&_BV(SPI2X)));
    }
}
void SetRenderingParameters(uint8_t first,uint8_t lines){first_render_line=first;render_lines_count=lines;}
static uint16_t logical_sector(sdc_struct_t *sd){return ((sd->cclus-sd->fclus)/37)*2+sd->csec;}
static uint8_t data_byte(uint16_t offset,uint8_t id){return offset*37U+id*11U+(offset>>9)*17U;}
uint8_t MockInit(sdc_struct_t *sd){
    sd->flags=SDC_FLAGS_INIT|SDC_FLAGS_FAT32|SDC_FLAGS_CRCOFF;sd->csize=2;return 0;
}
void MockRoot(sdc_struct_t *sd){sd->fclus=sd->cclus=1;sd->csec=0;}
void MockReset(sdc_struct_t *sd){sd->cclus=sd->fclus;sd->csec=0;}
void MockSelect(sdc_struct_t *sd,uint32_t cluster){sd->fclus=sd->cclus=cluster;sd->csec=0;}
uint32_t MockCluster(sdc_struct_t *sd,uint8_t *e){
    (void)sd;return (uint32_t)e[26]|((uint32_t)e[27]<<8)|((uint32_t)e[20]<<16)|((uint32_t)e[21]<<24);
}
static void entry(uint8_t *e,const char name[11],uint32_t cluster,uint32_t size){
    memset(e,0,32);memcpy(e,name,11);e[20]=cluster>>16;e[21]=cluster>>24;
    e[26]=cluster;e[27]=cluster>>8;memcpy(e+28,&size,4);
}
static void asset(uint8_t *e,const char *name,uint32_t sector,uint32_t size){
    memset(e,0,32);strcpy((char *)e,name);memcpy(e+16,&size,4);memcpy(e+20,&sector,4);
}
uint8_t MockRead(sdc_struct_t *sd){
    if(fail_read){fail_read=0;return 1;}
    if(sd->fclus==1){
        memset(sd->bufp,0xe5,512);
        if(sd->csec){
            memset(sd->bufp,0,512);
#if GAUNTLET_COLOR_WORDS || GAUNTLET_FULL_COLOR
            entry(sd->bufp,"GAUNT128UZE",0x12340011UL,137UL*512);
            if(!missing_bundle)entry(sd->bufp+32,"GAUNT256UZE",0x12340010UL,137UL*512);
#else
            entry(sd->bufp,"GAUNT256UZE",0x12340011UL,137UL*512);
            if(!missing_bundle)entry(sd->bufp+32,"GAUNT128UZE",0x12340010UL,137UL*512);
#endif
        }
        return 0;
    }
    uint16_t sector=logical_sector(sd);
    if(sector==121){
        memset(sd->bufp,0,512);memcpy(sd->bufp,bad_catalog?"BAD!":"GAF2",4);
        for(uint8_t i=1;i<16;++i)asset(sd->bufp+i*32,"UNUSED.DAT",128,1789);
    }else if(sector==122){
        memset(sd->bufp,0,512);
        asset(sd->bufp,"TEST.DAT",128,1789);
        asset(sd->bufp+32,"ABCDEFGH.DAT",132,700);
        asset(sd->bufp+64,"LOWER.DAT",134,1536);
    }else{
        uint16_t base=sector>=134?134:sector>=132?132:128;
        uint8_t id=base==134?0x30:base==132?0x20:0x10;
        uint16_t offset=(sector-base)*512;
        for(uint16_t i=0;i<512;++i)sd->bufp[i]=data_byte(offset+i,id);
    }
    return 0;
}
uint8_t MockNext(sdc_struct_t *sd){
    if(fail_next){fail_next=0;return 1;}
    if(sd->fclus==1){if(sd->csec)return 1;++sd->csec;return 0;}
    if(logical_sector(sd)+1>=137)return 1;
    if(++sd->csec==2){sd->csec=0;sd->cclus+=37;}
    /* FAT traversal may replace the shared sector cache. */
    memset(sd->bufp,0xcc,512);return 0;
}
static void fast(void){CHECK(SPCR==(_BV(SPE)|_BV(MSTR)) && (SPSR&_BV(SPI2X)));}
int main(void){
    check_support();
    CHECK(BootFsAvailable());CHECK(pf_mount(&state)==FR_OK);fast();
    CHECK(render_lines_count==1 && first_render_line==36 && state.sd.bufp==s240_lut);
    CHECK(BootFsOpen(0)==FR_NO_FILE && BootFsOpen(ASSET_COUNT+1)==FR_NO_FILE);
    for(uint8_t index=1;index<=11;++index){
        UINT got;CHECK(BootFsOpen(index)==FR_OK && state.fsize==1789);
        CHECK(pf_read(output,513,&got)==FR_OK && got==513);
        for(uint16_t i=0;i<got;++i)CHECK(output[i]==data_byte(i,0x10));
        fast();
    }
    bad_catalog=1;CHECK(BootFsOpen(1)==FR_NO_FILESYSTEM);bad_catalog=0;
    CHECK(pf_open("TEST.DAT")==FR_OK && state.fsize==1789);fast();
    const uint16_t counts[7]={0,1,7,511,512,513,1024};
    for(uint16_t offset=0;offset<=1789;++offset)for(uint8_t c=0;c<7;++c){
        CHECK(pf_lseek(offset)==FR_OK);fast();memset(output,0xa5,sizeof output);
        UINT got=65535,n=counts[c];if(n>1789-offset)n=1789-offset;
        CHECK(pf_read(output+1,counts[c],&got)==FR_OK && got==n);fast();
        CHECK(state.fptr==offset+n && output[0]==0xa5);
        for(uint16_t i=0;i<n;++i)CHECK(output[1+i]==data_byte(offset+i,0x10));
        for(uint16_t i=n+1;i<sizeof output;++i)CHECK(output[i]==0xa5);
    }
    UINT got;
    CHECK(pf_lseek(0)==FR_OK && pf_read(0,800,&got)==FR_OK && got==800);
    CHECK(pf_read(output,1024,&got)==FR_OK && got==989);
    for(uint16_t i=0;i<989;++i)CHECK(output[i]==data_byte(800+i,0x10));
    CHECK(pf_lseek(0xffffffffUL)==FR_OK && state.fptr==1789);
    CHECK(pf_read(output,1,&got)==FR_OK && got==0);
    CHECK(pf_lseek(512)==FR_OK && pf_read(s240_lut,512,&got)==FR_OK && got==512);
    for(uint16_t i=0;i<512;++i)CHECK(s240_lut[i]==data_byte(512+i,0x10));
    CHECK(pf_open("ABCDEFGH.DAT")==FR_OK && state.fsize==700);
    CHECK(pf_read(output,1024,&got)==FR_OK && got==700);
    for(uint16_t i=0;i<700;++i)CHECK(output[i]==data_byte(i,0x20));
    CHECK(pf_open("LOWER.DAT")==FR_OK && state.fsize==1536);
    CHECK(pf_lseek(1536)==FR_OK && pf_read(output,1,&got)==FR_OK && got==0);
    CHECK(pf_open("MISSING.DAT")==FR_NO_FILE);
    CHECK(pf_read(output,1,&got)==FR_NOT_OPENED && got==0);
    CHECK(pf_open("TOOLONG99.DAT")==FR_NO_FILE && pf_open("A.XYZQ")==FR_NO_FILE);
    CHECK(pf_open("TEST.DAT")==FR_OK);fail_read=1;
    CHECK(pf_read(output,1,&got)==FR_DISK_ERR && got==0);fast();
    CHECK(pf_open("TEST.DAT")==FR_OK);fail_next=1;
    CHECK(pf_lseek(1024)==FR_DISK_ERR);fast();
    bad_catalog=1;CHECK(pf_open("TEST.DAT")==FR_NO_FILESYSTEM);bad_catalog=0;
    missing_bundle=1;CHECK(pf_mount(&state)==FR_NO_FILE);fast();missing_bundle=0;
    passed=1;test_done();for(;;);
}
