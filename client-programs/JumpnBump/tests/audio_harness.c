/* Run the production loader/mixer against wrapping RAM and a real bundle. */
#define M18_RAM_TILES 36
#define M18_MAX_SPLITS 1
#include "../audio/JnbAudio.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
volatile uint8_t GPIOR0,GPIOR1,GPIOR2,m18_loading_raster;
uint8_t rcproam_vm_ram_tiles[M18_RAM_TILES*64];
static uint8_t ram[4*1024*1024],file[2*1024*1024],banks;
static uint32_t pos,max_write,max_read;
static unsigned file_sector,file_reads,file_len;
static unsigned spi_reads;
uint8_t SpiRamInitGetSize(void){memset(ram,0xa7,sizeof ram);max_read=max_write=0;return banks;}
void SpiRamSeqReadStart(uint8_t bank,uint16_t a){spi_reads++;pos=((uint32_t)bank<<16)|a;}
uint8_t SpiRamSeqReadU8(void){if(pos>max_read)max_read=pos;return ram[(pos++)%((uint32_t)banks<<16)];}
void SpiRamSeqReadEnd(void){}
void SpiRamSeqWriteStart(uint8_t bank,uint16_t a){pos=((uint32_t)bank<<16)|a;}
void SpiRamSeqWriteU8(uint8_t b){if(pos>max_write)max_write=pos;ram[(pos++)%((uint32_t)banks<<16)]=b;}
void SpiRamSeqWriteEnd(void){}
uint8_t SpiRamReadU8(uint8_t bank,uint16_t a){SpiRamSeqReadStart(bank,a);return SpiRamSeqReadU8();}
void SpiRamWriteFrom(uint8_t bank,uint16_t a,void *src,uint16_t n){SpiRamSeqWriteStart(bank,a);uint8_t *p=src;while(n--)SpiRamSeqWriteU8(*p++);}
void M18BootFsSharedSpiIdle(void){}
void M18BootFsSpiRamEarlySetup(void){}
uint8_t M18BootFsMount(M18FsState *fs){(void)fs;file_sector=file_reads=0;return 1;}
uint8_t M18BootFsOpenSelf(M18FsState *fs){(void)fs;return 1;}
uint8_t M18BootFsSkipSectors(M18FsState *fs,uint16_t n){(void)fs;file_sector+=n;return 1;}
uint8_t M18FSNextSector(M18FsState *fs){(void)fs;file_sector++;return 0;}
uint8_t M18FSReadSector(M18FsState *fs){(void)fs;file_reads++;if((file_sector+1)*512>file_len)return 1;memcpy(rcproam_vm_ram_tiles,file+file_sector*512,512);return 0;}
void SpiRamReadInto(uint8_t bank,uint16_t a,void *dst,uint16_t n){SpiRamSeqReadStart(bank,a);uint8_t *p=dst;while(n--)*p++=SpiRamSeqReadU8();}
static uint8_t consume(uint8_t count){
    while(count--){uint8_t rd=GPIOR0;if(rd==jnb_audio_write)break;GPIOR1=jnb_audio_ring[rd];GPIOR0=rd+1;}
    return GPIOR1;
}
static uint32_t crc32(const uint8_t *p,uint32_t n){
    uint32_t crc=UINT32_MAX;while(n--){crc^=*p++;for(uint8_t j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xedb88320UL:0);}
    return ~crc;
}
int main(int argc,char **argv){
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);file_len=fread(file,1,sizeof file,f);fclose(f);
    assert(file_len>121*512+512+46*512+JNB_SFX_BYTES);
    for(unsigned size=0;size<8;size++){
        static const uint8_t sizes[]={0,1,2,4,8,16,32,64};banks=sizes[size];jnb_audio_loaded=0;
        assert(JnbLoadAssets(0x1000,32768)==(banks>=2));
        if(banks<2)continue;
        assert(jnb_music_available==(banks>=JNB_MUSIC_BANKS));
        for(unsigned x=0;x<240;x++)assert(jnb_audio_ring[x]==0x07);
        assert(max_write<((uint32_t)banks<<16));
        assert(file_reads==1+114+(JNB_SFX_BYTES>>9)+(jnb_music_available?(JNB_MUSIC_BYTES>>9):0));
        unsigned expected=16*256+file[(122*512)] + ((unsigned)file[122*512+1]<<8);
        assert(ram[0]+((unsigned)ram[1]<<8)==expected);
        expected=0x1000+file[168*512]+((unsigned)file[168*512+1]<<8);
        assert(ram[JNB_MENU_MAP]+((unsigned)ram[JNB_MENU_MAP+1]<<8)==expected);
        uint32_t foreground=((uint32_t)(banks-1)<<16)|0xd000UL;
        assert(!memcmp(ram+foreground,file+214*512,11264));
        /* Independent bit-by-bit reference: all world pixels, both flips. */
        for(unsigned y=0;y<256;y++)for(unsigned x=0;x<352;x++){
            uint16_t normal=0,reverse=0;
            for(unsigned k=0;k<16;k++){
                unsigned xx=x+k;
                unsigned hidden=xx<352 && (file[214*512+y*44+xx/8]&(128u>>(xx&7)));
                if(!hidden){normal|=0x8000u>>k;reverse|=1u<<k;}
            }
            unsigned reads_before=spi_reads;
            assert(JnbForegroundVisible(x,y,0)==normal);
            assert(JnbForegroundVisible(x,y,1)==reverse);
            unsigned present=pgm_read_byte(jnb_foreground_presence+(y>>3)*11u+(x>>5));
            assert(spi_reads-reads_before==(present?2u:0u));
        }
        for(unsigned c=0;c<(jnb_music_available?8u:5u);c++){
            assert(crc32(ram+jnb_clip_offsets[c],jnb_clip_bytes[c])==jnb_clip_crc32[c]);
        }
        JnbAudioInit();assert(jnb_audio_loaded && jnb_audio_write==255);
        uint32_t music_cursor=((AudioState *)(void *)(ram+JNB_AUDIO_STATE))->music.cursor;
        for(unsigned i=0;i<120;i++){consume(64);JnbAudioService();}
        if(!jnb_music_available)assert(((AudioState *)(void *)(ram+JNB_AUDIO_STATE))->music.cursor==music_cursor);
        JnbAudioSfx(2);unsigned varying=0,last=GPIOR1;
        for(unsigned i=0;i<20;i++){JnbAudioService();uint8_t v=consume(64);varying+=v!=last;last=v;}
        assert(varying>2);
        if(!jnb_music_available){
            for(unsigned n=0;n<400;n++){consume(64);JnbAudioService();}
            assert(GPIOR1>=127 && GPIOR1<=129);
        }
        /* SPI/net/compositor ownership gate leaves decoder state untouched. */
        AudioState before;memcpy(&before,ram+JNB_AUDIO_STATE,sizeof before);
        m18_loading_raster=1;JnbAudioService();m18_loading_raster=0;
        assert(!memcmp(&before,ram+JNB_AUDIO_STATE,sizeof before));
        printf("PASS %u KiB: %s, bounded cache, decoded SFX and ownership gate\n",banks*64,jnb_music_available?"music+SFX":"SFX only");
    }
    banks=2;uint8_t old=file[122*512],old_hi=file[122*512+1];file[122*512]=255;file[122*512+1]=255;
    assert(!JnbLoadAssets(0x1000,32768));file[122*512]=old;file[122*512+1]=old_hi;
    old=file[168*512];old_hi=file[168*512+1];
    file[168*512]=255;file[168*512+1]=255;
    assert(!JnbLoadAssets(0x1000,32768));file[168*512]=old;file[168*512+1]=old_hi;
    puts("PASS invalid row offsets rejected before use");return 0;
}
