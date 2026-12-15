#include <avr/io.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include <string.h>
#include "../rcproam_spivram_mode.h"
#include "m18_bootfs.h"
#include "JnbAudio.h"
#include "jnb_edge_cache.h"
#include "../network/jnb_net_memory.h"
#include "../data/mode18_foreground_presence.inc"
#if defined(__AVR__) && M18_ASM_BLIT
extern void JnbMixSfxSamples(volatile uint8_t *,uint8_t);
#endif
#define JNB_AUDIO_LUT_DEFINE
#include "../data/audio/layout.h"
typedef char SfxCacheBeforeNetwork[JNB_SFX_BASE+2*JNB_SFX_BYTES<=0xd000UL?1:-1];
typedef char MenuMapBeforeMusic[JNB_MENU_MAP+46*512UL<=JNB_MUSIC_BASE?1:-1];
typedef char MusicCacheBeforeForeground[JNB_MUSIC_BASE+2*JNB_MUSIC_BYTES<=(JNB_MUSIC_BANKS-1UL)*65536UL+0xd000UL?1:-1];

uint8_t jnb_ram_banks,jnb_music_available,jnb_audio_loaded;
uint8_t jnb_asset_error;
volatile uint8_t jnb_audio_ring[256];
volatile uint8_t jnb_audio_write,jnb_audio_decode_state,jnb_audio_underruns;
static volatile uint8_t effect_request=255,song_request=255;
static uint8_t service_busy;
extern volatile uint8_t m18_loading_raster;
typedef struct {uint32_t cursor,end;uint8_t id;} Stream;
typedef struct {Stream music,sfx;uint8_t write,song;} AudioState;
typedef char EdgeCacheShape[(JNB_EDGE_CACHE_LINES==256 &&
    JNB_EDGE_CACHE_PAIR_BYTES==JNB_EDGE_CACHE_LINES*3 &&
    (JNB_EDGE_CACHE_PAIR_BYTES&255)==0)?1:-1];
typedef char EdgeCacheAfterState[(JNB_AUDIO_STATE+sizeof(AudioState)<=JNB_EDGE_CACHE_BASE)?1:-1];
typedef char NetworkBackupAfterAudio[(JNB_AUDIO_STATE+sizeof(AudioState)<=JNB_NET_TILE_BACKUP)?1:-1];
typedef char NetworkStoreBeforeAudio[(JNB_NET_STORE+JNB_NET_STATE_BYTES<=JNB_AUDIO_STATE)?1:-1];
typedef char EdgeCacheBeforeMenu[(JNB_EDGE_CACHE_END<=JNB_MENU_MAP)?1:-1];
static void read_block(uint32_t a,void *dst,uint8_t n){
    if(n)SpiRamReadInto(a>>16,(uint16_t)a,dst,n);
}
static void write_block(uint32_t a,const void *src,uint8_t n){
    if(n)SpiRamWriteFrom(a>>16,(uint16_t)a,(void *)src,n);
}
uint8_t JnbLoadAssets(uint16_t row_base,uint16_t row_bytes){
#define LOAD_FAIL(n) do{jnb_asset_error=(n);return 0;}while(0)
    jnb_asset_error=0;
    /* Before audio starts, its ring is a SPI-free one-line progress image. */
    memset((void *)jnb_audio_ring,255,240);
    /* Destructive size probing is confined to startup, before VRAM/audio/net. */
    M18BootFsSharedSpiIdle();jnb_ram_banks=SpiRamInitGetSize();
    if(jnb_ram_banks<2)LOAD_FAIL(1);
    jnb_music_available=jnb_ram_banks>=JNB_MUSIC_BANKS;
    /* SD sector buffer and FAT state borrow compositor scratch only at boot. */
    M18FsState *fs=(M18FsState *)(void *)(rcproam_vm_ram_tiles+512);
    if(!M18BootFsMount(fs))LOAD_FAIL(2);
    if(!M18BootFsOpenSelf(fs))LOAD_FAIL(3);
    if(!M18BootFsSkipSectors(fs,121))LOAD_FAIL(4);
    if(M18FSReadSector(fs))LOAD_FAIL(5);
    uint8_t *b=rcproam_vm_ram_tiles;
    if(memcmp_P(b,PSTR("JNBAUD05"),8))LOAD_FAIL(6);
    uint32_t dst=0;uint16_t sum=0;
    uint8_t clip=0,group_end=5,acc=128,state=0;
    uint32_t left=pgm_read_dword(jnb_clip_ad4_bytes);
    uint8_t *pcm=rcproam_vm_ram_tiles+768;
    uint16_t sectors=114u+(JNB_SFX_BYTES>>9)+(jnb_music_available?(JNB_MUSIC_BYTES>>9):0);
    uint16_t progress_error=0;uint8_t progress=0;
    for(uint16_t sector=0;sector<sectors;sector++){
        if(M18FSNextSector(fs))LOAD_FAIL(12);
        if(M18FSReadSector(fs))LOAD_FAIL(7);
        for(uint16_t i=0;i<512;i++)sum+=b[i];
        if(sector<92){
            /* The first two maps contain offsets into linked flash rows. */
            for(uint16_t i=0;i<512;i+=2){
                uint16_t offset=(uint16_t)b[i]|((uint16_t)b[i+1]<<8);
                if((sector%46u)*512u+i<23232u){if(offset>=row_bytes || (offset&7))LOAD_FAIL(8);}
                uint16_t ptr=row_base+offset;
                rcproam_vm_ram_tiles[i]=ptr;rcproam_vm_ram_tiles[i+1]=ptr>>8;
            }
        }
        M18BootFsSpiRamEarlySetup();
        if(sector<114){
            SpiRamWriteFrom(dst>>16,(uint16_t)dst,b,512);dst+=512;
        }else{
            /* Decode the SD ADPCM once. Playback reads the larger PCM cache
             * with sequential SPI transfers instead of decoding in real time. */
            for(uint16_t i=0;i<512;i++){
                uint8_t packed=b[i];
                for(uint8_t half=0;half<2;half++){
                    uint8_t sample=128;
                    if(clip<group_end){
                        uint8_t code=half?packed>>4:packed&15;
                        uint16_t ix=(uint16_t)state*32u+code*2u;
                        acc+=pgm_read_byte(jnb_adpcm_lut+ix);
                        state=pgm_read_byte(jnb_adpcm_lut+ix+1);
                        sample=acc;
                    }
                    pcm[i*2+half]=sample;
                }
                if(clip<group_end && !--left){
                    clip++;acc=128;state=0;
                    if(clip<group_end)left=pgm_read_dword(jnb_clip_ad4_bytes+clip);
                }
            }
            SpiRamWriteFrom(dst>>16,(uint16_t)dst,pcm,1024);dst+=1024;
        }
        if(sector==45){
            if(sum!=JNB_MAP_SUM)LOAD_FAIL(9);
            sum=0;dst=JNB_MENU_MAP;
        }
        if(sector==91){
            if(sum!=JNB_MENU_SUM)LOAD_FAIL(13);
            sum=0;dst=((uint32_t)(jnb_ram_banks-1)<<16)|0xd000UL;
        }
        if(sector==113){
            if(sum!=JNB_FOREGROUND_SUM)LOAD_FAIL(14);
            sum=0;dst=JNB_SFX_BASE;
        }
        if(sector==113+(JNB_SFX_BYTES>>9)){
            if(sum!=JNB_SFX_SUM)LOAD_FAIL(10);
            sum=0;dst=JNB_MUSIC_BASE;
            clip=5;group_end=8;acc=128;state=0;
            left=pgm_read_dword(jnb_clip_ad4_bytes+5);
        }
        progress_error+=240;
        while(progress_error>=sectors){
            progress_error-=sectors;jnb_audio_ring[progress++]=0x07;
        }
    }
    if(jnb_music_available && sum!=JNB_MUSIC_SUM)LOAD_FAIL(11);
    /* Preserve only the strips modified by the title and status writer. */
    for(uint8_t strip=0;strip<4;strip++){
        uint16_t sy=strip==0?40:strip==1?64:strip==2?80:256;
        for(uint8_t y=0;y<8;y++){
            uint32_t src=(uint32_t)(sy+y)*88;
            read_block(src,rcproam_vm_ram_tiles,88);
            write_block(JNB_MAP_BACKUP+(uint16_t)strip*704+(uint16_t)y*88,rcproam_vm_ram_tiles,88);
        }
    }
#if defined(__AVR__) && M18_ASM_BLIT
    /* FAT state and PCM scratch are now dead. Reuse the first 768 bytes to
     * transpose the immutable arena edge pointers; no AVR SRAM is added. */
    JnbBuildEdgeCache(rcproam_vm_ram_tiles);
#endif
    return 1;
#undef LOAD_FAIL
}
static void select_stream(Stream *s,uint8_t id){
    s->cursor=pgm_read_dword(jnb_clip_offsets+id);
    s->end=s->cursor+pgm_read_dword(jnb_clip_bytes+id);
    s->id=id;
}
void JnbAudioInit(void){
    AudioState s;memset(&s,0,sizeof s);
    select_stream(&s.music,5);select_stream(&s.sfx,0);s.sfx.cursor=s.sfx.end;
    memset((void *)jnb_audio_ring,0x80,sizeof jnb_audio_ring);
    GPIOR0=0;GPIOR1=128;GPIOR2=0;jnb_audio_decode_state=0;jnb_audio_write=0;jnb_audio_underruns=0;
    write_block(JNB_AUDIO_STATE,&s,sizeof s);
    jnb_audio_loaded=1;
    JnbAudioFill(); /* Startup already owns the SPI-free loading raster. */
}
void JnbAudioSfx(uint8_t id){
    if(id<5 && (effect_request==255 || id==2 || (effect_request!=2 && id>=3)))effect_request=id;
}
#if !defined(__AVR__) || !M18_ASM_BLIT
uint16_t JnbForegroundVisible(uint16_t x,uint16_t y,uint8_t flip){
    if(x>=352u || y>=256u)return 0xffffu;
    if(!pgm_read_byte(jnb_foreground_presence+(y>>3)*11u+(x>>5)))return 0xffffu;
    uint8_t col=x>>3,shift=x&7u;
    uint16_t a=0xd000u+y*44u+col;
    SpiRamSeqReadStart(jnb_ram_banks-1,a);
    uint16_t blocked=(uint16_t)SpiRamSeqReadU8()<<8;
    if(col<43)blocked|=SpiRamSeqReadU8();
    uint8_t next=col<42?SpiRamSeqReadU8():0;
    SpiRamSeqReadEnd();
    if(shift)blocked=(blocked<<shift)|(next>>(8u-shift));
    if(flip){
        uint16_t reverse=0;
        for(uint8_t i=0;i<16;i++){reverse=(reverse<<1)|(blocked&1u);blocked>>=1;}
        blocked=reverse;
    }
    return ~blocked;
}
#endif
void JnbAudioMusic(uint8_t song){if(song<3)song_request=song;}
void JnbAudioFillBorrow(void *workspace){
    if(!jnb_audio_loaded || service_busy)return;
    if((uint8_t)(jnb_audio_write+1)==GPIOR0)return;
    service_busy=1;
    AudioState *s=workspace;read_block(JNB_AUDIO_STATE,s,sizeof *s);
    if(effect_request<5){select_stream(&s->sfx,effect_request);effect_request=255;}
    if(song_request<3){if(s->song!=song_request){select_stream(&s->music,5+song_request);s->song=song_request;}song_request=255;}
    uint16_t budget=320;
    while(budget){
        uint8_t free=(uint8_t)(GPIOR0-s->write-1u);
        if(!free)break;
        uint8_t n=free>64?64:free;
        if(n>budget)n=budget;
        uint16_t room=256u-s->write;
        if(n>room)n=room;
        if(jnb_music_available){
            if(s->music.cursor==s->music.end)select_stream(&s->music,s->music.id);
            uint32_t remaining=s->music.end-s->music.cursor;
            if(n>remaining)n=remaining;
        }
        uint8_t effect_active=s->sfx.cursor!=s->sfx.end;
        if(effect_active){
            uint32_t remaining=s->sfx.end-s->sfx.cursor;
            if(n>remaining)n=remaining;
        }
        volatile uint8_t *out=jnb_audio_ring+s->write;
        if(jnb_music_available){
            uint32_t a=s->music.cursor;
            SpiRamReadInto(a>>16,(uint16_t)a,(void *)out,n);
            s->music.cursor+=n;
        }else for(uint8_t i=0;i<n;i++)out[i]=128;
        if(effect_active){
            uint32_t a=s->sfx.cursor;
            SpiRamSeqReadStart(a>>16,(uint16_t)a);
#if defined(__AVR__) && M18_ASM_BLIT
            JnbMixSfxSamples(out,n);
#else
            for(uint8_t i=0;i<n;i++){
                int16_t mix=(int16_t)out[i]+((int16_t)SpiRamSeqReadU8()-128)*3/4;
                if(mix<0)mix=0;
                if(mix>255)mix=255;
                out[i]=mix;
            }
#endif
            SpiRamSeqReadEnd();s->sfx.cursor+=n;
        }
        s->write+=n;jnb_audio_write=s->write;budget-=n;
    }
    write_block(JNB_AUDIO_STATE,s,sizeof *s);
    service_busy=0;
}

void JnbAudioFill(void){
    AudioState s;JnbAudioFillBorrow(&s);
}
#ifdef __AVR__
typedef char AudioStateFitsRowScratch[sizeof(AudioState)<=RCPROAM_VM_SCAN_COLS?1:-1];
#endif

void JnbAudioService(void){
    if(!m18_loading_raster){
        /* A nested active field must not take SPI during a long refill. */
        m18_loading_raster=1;
        JnbAudioFill();
        m18_loading_raster=0;
    }
}
