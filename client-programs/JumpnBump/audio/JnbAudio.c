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
#include "../data/audio/uzmod_meta.h"
#if defined(__AVR__) && M18_ASM_BLIT
extern void JnbMixSfxSamples(volatile uint8_t *,uint8_t);
#endif
#include "../data/audio/layout.h"

typedef char SfxCacheBeforeNetwork[JNB_SFX_BASE+2*JNB_SFX_BYTES<=0xd000UL?1:-1];
typedef char MenuMapBeforeMusic[JNB_MENU_MAP+46*512UL<=JNB_MUSIC_BASE?1:-1];

/* Compact PROGMEM tables (12 B SFX offsets, 24 B ADPCM4_FAST16 tables, 4 B strip rows). */
static const uint16_t jnb_sfx_off[6] PROGMEM={0x7000u,0x7a00u,0xa6b8u,0xaec6u,0xba6au,0xc6e6u};
static const uint8_t  jnb_ad4_steps[16] PROGMEM={1,2,3,4,6,9,13,18,25,35,49,68,88,106,120,127};
static const int8_t   jnb_ad4_adj[8] PROGMEM={-1,-1,-1,0,1,2,3,4};
static const uint16_t jnb_strip_src[4] PROGMEM={5u*704u,8u*704u,10u*704u,32u*704u};
static const uint8_t  jnb_magic[8] PROGMEM={'J','N','B','A','U','D','0','6'};

uint8_t jnb_ram_banks,jnb_music_available,jnb_audio_loaded;
uint8_t jnb_asset_error;
volatile uint8_t jnb_audio_ring[256];
volatile uint8_t jnb_audio_write,jnb_audio_decode_state,jnb_audio_underruns;
static volatile uint8_t effect_request=255,song_request=255;
static uint8_t service_busy;
extern volatile uint8_t m18_loading_raster;

/* Persistent audio + ESP8266 UZMOD state in SPI RAM (0 B AVR .bss).
 * Keep ad_acc/ad_state/ad_prev first for compact zero-offset AVR loads. */
typedef struct {
    uint8_t  ad_acc,ad_state,ad_prev;
    uint8_t  song,cp_mode; /* cp_mode: 0=off, 1=offline binary PING, 2=online PA7 mux */
    uint8_t  inflight,cp_age,rx_rem,rx_pcm_rem,online_init;
    uint16_t sfx_cur,sfx_end;
    uint16_t mod_page;    /* flash offset >> 8 (4 KiB aligned, < 2 MiB) */
} AudioState;

typedef char EdgeCacheShape[(JNB_EDGE_CACHE_LINES==256 &&
    JNB_EDGE_CACHE_PAIR_BYTES==JNB_EDGE_CACHE_LINES*3 &&
    (JNB_EDGE_CACHE_PAIR_BYTES&255)==0)?1:-1];
typedef char EdgeCacheAfterState[(JNB_AUDIO_STATE+sizeof(AudioState)<=JNB_EDGE_CACHE_BASE)?1:-1];
typedef char NetworkBackupAfterAudio[(JNB_AUDIO_STATE+sizeof(AudioState)<=JNB_NET_TILE_BACKUP)?1:-1];
typedef char NetworkStoreBeforeAudio[(JNB_NET_STORE+JNB_NET_STATE_BYTES<=JNB_AUDIO_STATE)?1:-1];
typedef char EdgeCacheBeforeMenu[(JNB_EDGE_CACHE_END<=JNB_MENU_MAP)?1:-1];
#ifdef __AVR__
typedef char AudioStateFitsRowScratch[sizeof(AudioState)<=RCPROAM_VM_SCAN_COLS?1:-1];
#endif

static __attribute__((noinline)) void load_state(AudioState *s){
    SpiRamReadInto(0u,(uint16_t)JNB_AUDIO_STATE,s,sizeof *s);
}
static __attribute__((noinline)) void save_state(const AudioState *s){
    SpiRamWriteFrom(0u,(uint16_t)JNB_AUDIO_STATE,(void *)s,sizeof *s);
}

#if defined(__AVR__) && JNB_UZENET
#include <util/atomic.h>
extern u8 um_write(u8);
extern u8 UartUnreadCount(void);
extern s16 UartReadChar(void);
extern void InitUartRxBuffer(void);
extern void InitUartTxBuffer(void);
extern volatile u8 uart_tx_head,uart_tx_tail;
extern u16 GetVsyncCounter(void);
extern void WaitVsync(int);
extern void JnbNetSetBaud(u8 ubrr);

#define JNB_CP_UBRR_149K 23u

/* Combined APU_CONFIG(27) + MOD_LOAD header(7) = 34 B. */
static const uint8_t jnb_apu_start[34] PROGMEM={
    0xA6u,0x78u,24u,
    4u,2u,2u,1u,
    0xBBu,0x1Eu,0u,0u,  /* 7867 Hz (15734/2, 2x linear interp on AVR) */
    0u,0u,0u,0u,
    60u,0u,
    230u,0u,
    0u,0u,0u,0u,0u,0u,
    0u,0u,
    0xA6u,0x79u,12u,0x11u,7u,0u,0u
};
/* CRC-8 binary COPROC_CMD_PING open frame: baud=149148, arena=default, flags=SHORT_ACK (0x08) */
static const uint8_t jnb_cp_open[15] PROGMEM={
    0xA5u,0x01u,0x00u,0x00u,0x08u,0x00u,
    0x9Cu,0x46u,0x02u,0x00u,0x00u,0x00u,0x08u,0x00u,0x97u
};
static const uint8_t jnb_fslot_hdr[6] PROGMEM={0xA5u,0x53u,0u,4u,20u,0u};
/* First 3 zero bytes also serve as 3-byte zero padding for MOD_CTL song switch. */
static const uint8_t jnb_fslot_tail[19] PROGMEM={
    0u,0u,0u,
    'J','N','B','M','O','D','0','1',
    (uint8_t)JNB_UZMOD_BYTES,(uint8_t)(JNB_UZMOD_BYTES>>8),
    (uint8_t)(JNB_UZMOD_BYTES>>16),(uint8_t)(JNB_UZMOD_BYTES>>24),
    (uint8_t)JNB_UZMOD_CRC32,(uint8_t)(JNB_UZMOD_CRC32>>8),
    (uint8_t)(JNB_UZMOD_CRC32>>16),(uint8_t)(JNB_UZMOD_CRC32>>24)
};
static const uint8_t jnb_fw_hdr[6] PROGMEM={0xA5u,0x51u,0u,4u,8u,2u};
static const uint8_t jnb_apu_ren[7] PROGMEM={0xA6u,0x7Au,4u,46u,0u,0xFFu,0u};
static const uint8_t jnb_cp_exit[3] PROGMEM={0xA6u,0xFFu,0u};
static const uint8_t jnb_song_hdr[5] PROGMEM={0xA6u,0x79u,6u,0x12u,4u};
static const uint8_t jnb_mod_tail[3] PROGMEM={1u,255u,0u};

static __attribute__((noinline)) uint8_t ring_free(void){
    return (uint8_t)(GPIOR0-jnb_audio_write-1u);
}
static __attribute__((noinline)) uint8_t cp_vsync8(void){
    uint8_t v;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){v=(uint8_t)GetVsyncCounter();}
    return v;
}
static __attribute__((noinline)) void cp_putc(uint8_t b){
    while(!um_write(b)){}
}
static __attribute__((noinline)) void cp_put_P(const uint8_t *p,uint8_t n){
    while(n--)cp_putc(pgm_read_byte(p++));
}
static __attribute__((noinline)) void cp_put_page(uint16_t pg){
    cp_putc(0u);cp_putc((uint8_t)pg);cp_putc((uint8_t)(pg>>8));cp_putc(0u);
}
static __attribute__((noinline)) int16_t cp_getc(void){
    uint8_t t0=cp_vsync8();
    for(;;){
        int16_t c=UartReadChar();
        if(c>=0)return c;
        if((uint8_t)(cp_vsync8()-t0)>=30u)return -1;
    }
}
static __attribute__((noinline)) void cp_reset_ad(AudioState *s){
    s->ad_acc=128u;s->ad_state=0u;s->ad_prev=128u;
    s->inflight=0u;s->cp_age=0u;jnb_audio_decode_state=0u;
}
static __attribute__((noinline)) uint8_t cp_enter_at(void){
    JnbNetSetBaud(JNB_CP_UBRR_149K);
    cp_put_P(jnb_cp_exit,3u);
    WaitVsync(2);
    JnbNetSetBaud(0u);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    for(uint8_t attempt=0;attempt<2u;attempt++){
        cp_put_P(jnb_cp_open,sizeof jnb_cp_open);
        uint8_t seen=0;
        for(;;){
            int16_t c=cp_getc();
            if(c<0)break;
            if((uint8_t)c==0x81u && seen){
                WaitVsync(3);
                JnbNetSetBaud(JNB_CP_UBRR_149K);
                return 1;
            }
            seen=((uint8_t)c==0xA6u);
        }
    }
    UCSR0B=0;
    return 0;
}
static uint8_t cp_read_n(uint8_t *dst,uint8_t n){
    while(n--){int16_t v=cp_getc();if(v<0)return 0;*dst++=(uint8_t)v;}
    return 1;
}
/* Receives a framed 0xA5 reply during boot into rcproam_vm_ram_tiles+768 (0 B stack). */
static __attribute__((noinline)) uint8_t cp_recv_a5(uint8_t expect_op){
    uint8_t *dst=rcproam_vm_ram_tiles+768;
    for(;;){
        int16_t c=cp_getc();
        if(c<0)return 0;
        if((uint8_t)c!=0xA5u)continue;
        if(!cp_read_n(dst,5u) || dst[4])return 0;
        uint8_t op=dst[0],len=dst[3];
        if(!(dst[2]&4u))len++;
        return cp_read_n(dst,len) && op==expect_op;
    }
}
static __attribute__((noinline)) void cp_send_fslot(uint8_t op){
    cp_put_P(jnb_fslot_hdr,6u);cp_putc(op);cp_put_P(jnb_fslot_tail,19u);
}
static __attribute__((noinline)) void cp_poll_tx(AudioState *s){
    uint8_t free=(uint8_t)((uart_tx_tail-uart_tx_head-1u)&(UART_TX_BUFFER_SIZE-1u));
    uint8_t now=cp_vsync8();
    if(s->inflight && (uint8_t)(now-s->cp_age)>=12u){s->inflight=0u;jnb_audio_decode_state=0u;}
    if(s->online_init){
        if(free>=44u){
            cp_put_P(jnb_apu_start,sizeof jnb_apu_start);
            cp_put_page(s->mod_page);
            cp_putc(s->song);cp_put_P(jnb_mod_tail,3u);
            s->online_init=0u;
        }
        return;
    }
    if(song_request<3u){
        if(free>=10u){
            if(s->song!=song_request){
                s->song=song_request;
                cp_put_P(jnb_song_hdr,5u);cp_putc(s->song);cp_put_P(jnb_fslot_tail,3u);
            }
            song_request=255u;
        }
        return;
    }
    if(s->inflight<2u && (s->cp_mode==1u || ring_free()>=64u) && free>=8u){
        cp_put_P(jnb_apu_ren,7u);
        s->cp_age=now;
        s->inflight++;
    }
}
static __attribute__((noinline)) uint8_t cp_sync_uzmod_flash(M18FsState *fs,uint16_t *out_page){
    if(!cp_enter_at())return 0;
    cp_send_fslot(0u);
    if(!cp_recv_a5(0xD1u))goto fail_cp;
    uint8_t *rsp=rcproam_vm_ram_tiles+768;
    uint16_t pg=(uint16_t)rsp[5]|((uint16_t)rsp[6]<<8);
    *out_page=pg;
    if(rsp[0]==1u)return 1;
    if(rsp[0]!=2u)goto fail_cp;
    for(uint8_t sec=0;sec<JNB_UZMOD_SECTORS;sec++){
        if(M18FSNextSector(fs) || M18FSReadSector(fs))goto fail_cp;
        cp_put_P(jnb_fw_hdr,6u);
        cp_put_page(pg);
        cp_put_page(2u);
        {uint8_t *p=rcproam_vm_ram_tiles;uint16_t n=512u;do{cp_putc(*p++);}while(--n);}
        if(!cp_recv_a5(0x82u))goto fail_cp;
        pg+=2u;
        jnb_audio_ring[84u+sec]=0x07;
    }
    cp_send_fslot(1u);
    if(!cp_recv_a5(0xD1u) || rsp[0]!=5u)goto fail_cp;
    return 1;
fail_cp:
    cp_put_P(jnb_cp_exit,3u);UCSR0B=0;
    return 0;
}

static __attribute__((noinline)) uint8_t decode_ad4_nib(AudioState *s,uint8_t code){
    uint8_t mag=code&7u;
    uint8_t step=pgm_read_byte(jnb_ad4_steps+s->ad_state);
    uint8_t delta=(uint8_t)(((uint16_t)(uint8_t)(mag*2u+1u)*(uint16_t)step+4u)>>3);
    if(delta>127u)delta=127u;
    if(!delta)delta=1u;
    s->ad_acc=(code&8u)?(uint8_t)(s->ad_acc-delta):(uint8_t)(s->ad_acc+delta);
    int8_t ns=(int8_t)s->ad_state+(int8_t)pgm_read_byte(jnb_ad4_adj+mag);
    if(ns<0)ns=0;else if(ns>15)ns=15;
    s->ad_state=(uint8_t)ns;
    return s->ad_acc;
}
#endif

static __attribute__((noinline)) void mix_sfx_span(AudioState *s,volatile uint8_t *out,uint8_t n){
    if(s->sfx_cur==s->sfx_end)return;
    uint16_t rem=s->sfx_end-s->sfx_cur;
    if(n>rem)n=(uint8_t)rem;
    SpiRamSeqReadStart(0u,s->sfx_cur);
#if defined(__AVR__) && M18_ASM_BLIT
    JnbMixSfxSamples(out,n);
#else
    for(uint8_t i=0;i<n;i++){
        int16_t mix=(int16_t)out[i]+((int16_t)SpiRamSeqReadU8()-128)*3/4;
        if(mix<0)mix=0;
        if(mix>255)mix=255;
        out[i]=(uint8_t)mix;
    }
#endif
    SpiRamSeqReadEnd();
    s->sfx_cur+=n;
}

static void select_sfx(AudioState *s,uint8_t id){
    s->sfx_cur=pgm_read_word(jnb_sfx_off+id);
    s->sfx_end=pgm_read_word(jnb_sfx_off+id+1u);
}

#if defined(__AVR__) && JNB_UZENET
/* Compact 4-state 0xA6 parser: 0=sync, 1=op, 2=len, 3=payload (skip 4B hdr + decode ADPCM4). */
static __attribute__((noinline)) void feed_coproc_rx_byte(AudioState *s,uint8_t b){
    uint8_t st=jnb_audio_decode_state;
    if(st==0u){
        if(b==0xA6u)st=1u;
    }else if(st==1u){
        s->rx_pcm_rem=(b==0xF0u);st=2u;
    }else if(st==2u){
        s->rx_rem=b;
        if(b){s->rx_pcm_rem=(s->rx_pcm_rem && b>4u)?(uint8_t)(b-4u):0u;st=3u;}
        else st=0u;
    }else{
        if(s->rx_rem<=s->rx_pcm_rem){
            uint8_t s0=decode_ad4_nib(s,(uint8_t)(b&15u));
            uint8_t s1=decode_ad4_nib(s,(uint8_t)(b>>4));
            uint8_t wr=(uint8_t)(jnb_audio_write&0xFCu);
            uint8_t *out=(uint8_t *)(void *)jnb_audio_ring+wr;
            out[0]=(uint8_t)(((uint16_t)s->ad_prev+s0)>>1);
            out[1]=s0;
            out[2]=(uint8_t)(((uint16_t)s0+s1)>>1);
            out[3]=s1;
            s->ad_prev=s1;
            mix_sfx_span(s,out,4u);
            jnb_audio_write=(uint8_t)(wr+4u);
        }
        if(--s->rx_rem==0u){
            st=0u;
            if(s->rx_pcm_rem && s->inflight)s->inflight--;
        }
    }
    jnb_audio_decode_state=st;
}
#endif

uint8_t JnbLoadAssets(uint16_t row_base,uint16_t row_bytes){
    uint8_t err=1u;
    jnb_asset_error=0;
    memset((void *)jnb_audio_ring,255,240);
    M18BootFsSharedSpiIdle();jnb_ram_banks=SpiRamInitGetSize();
    if(jnb_ram_banks<2)goto fail;
    jnb_music_available=0;
    uint8_t *b=rcproam_vm_ram_tiles;
    M18FsState *fs=(M18FsState *)(void *)(b+512);
    err=2u;if(!M18BootFsMount(fs))goto fail;
    err=3u;if(!M18BootFsOpenSelf(fs))goto fail;
    err=4u;if(!M18BootFsSkipSectors(fs,121))goto fail;
    err=5u;if(M18FSReadSector(fs))goto fail;
    err=6u;for(uint8_t i=0;i<8u;i++)if(b[i]!=pgm_read_byte(jnb_magic+i))goto fail;
    uint8_t bank=0;
    uint16_t addr=0,sum=0;
    const uint8_t sectors=(uint8_t)(114u+JNB_SFX_PCM_SECTORS);
    for(uint8_t sector=0;sector<sectors;sector++){
        err=12u;if(M18FSNextSector(fs))goto fail;
        err=7u;if(M18FSReadSector(fs))goto fail;
        {uint8_t *p=b;uint16_t n=512u;do{sum+=*p++;}while(--n);}
        if(sector<92u){
            uint16_t *w=(uint16_t *)(void *)b;
            uint8_t i=0,lim=(sector==45u || sector==91u)?96u:0u;
            err=8u;
            do{
                uint16_t offset=*w;
                if(!lim || i<lim){
                    if(offset>=row_bytes || (offset&7u))goto fail;
                }
                *w++=row_base+offset;
            }while(++i);
        }
        M18BootFsSpiRamEarlySetup();
        SpiRamWriteFrom(bank,addr,b,512);addr+=512u;
        if(sector==45u){bank=1u;addr=0u;}
        else if(sector==91u){bank=(uint8_t)(jnb_ram_banks-1u);addr=0xd000u;}
        else if(sector==113u){bank=0u;addr=(uint16_t)JNB_SFX_BASE;}
        if(sector<120u)jnb_audio_ring[sector]=0x07;
    }
    err=10u;if(sum!=(uint16_t)(JNB_MAP_SUM+JNB_MENU_SUM+JNB_FOREGROUND_SUM+JNB_SFX_PCM_SUM))goto fail;

    AudioState *s=(AudioState *)(void *)(b+800);
    memset(s,0,sizeof *s);
#if defined(__AVR__) && JNB_UZENET
    if(cp_sync_uzmod_flash(fs,&s->mod_page))jnb_music_available=1;
    cp_reset_ad(s);
#else
    s->ad_acc=128u;s->ad_prev=128u;jnb_audio_decode_state=0;
#endif
    memset((void *)(jnb_audio_ring+120u),0x07,120u);
    M18BootFsSpiRamEarlySetup();
    s->cp_mode=jnb_music_available;
    s->online_init=jnb_music_available;
    save_state(s);

    uint16_t dst=(uint16_t)JNB_MAP_BACKUP;
    for(uint8_t strip=0;strip<4u;strip++){
        SpiRamReadInto(0u,pgm_read_word(jnb_strip_src+strip),b,704u);
        SpiRamWriteFrom(0u,dst,b,704u);
        dst+=704u;
    }
#if defined(__AVR__) && M18_ASM_BLIT
    JnbBuildEdgeCache(b);
#endif
    return 1;
fail:
    jnb_asset_error=err;
    return 0;
}

void JnbAudioInit(void){
    memset((void *)jnb_audio_ring,0x80,sizeof jnb_audio_ring);
    GPIOR0=0;GPIOR1=128;GPIOR2=0;jnb_audio_write=jnb_music_available?192u:0u;jnb_audio_underruns=0;
    jnb_audio_loaded=1;
    JnbAudioFill();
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
    service_busy=1;
    AudioState *s=workspace;load_state(s);
    if(effect_request<5){select_sfx(s,effect_request);effect_request=255;}
    uint8_t target=255u;
#if defined(__AVR__) && JNB_UZENET
    if(s->cp_mode){
        if(s->cp_mode==1u){
            int16_t c;
            while(ring_free()>=4u && (c=UartReadChar())>=0)
                feed_coproc_rx_byte(s,(uint8_t)c);
            cp_poll_tx(s);
        }
        target=32u;
    }
#endif
    for(;;){
        uint8_t wr=jnb_audio_write;
        uint8_t buffered=(uint8_t)(wr-GPIOR0);
        if(buffered>=target)break;
        uint8_t need=(uint8_t)(target-buffered);
        uint8_t room=(uint8_t)(0u-wr);
        if(room && need>room)need=room;
        volatile uint8_t *out=jnb_audio_ring+wr;
        memset((void *)out,128u,need);
        mix_sfx_span(s,out,need);
        jnb_audio_write=(uint8_t)(wr+need);
    }
    save_state(s);
    service_busy=0;
}

void JnbAudioFill(void){
    AudioState s;JnbAudioFillBorrow(&s);
}

void JnbAudioService(void){
    if(!m18_loading_raster){
        m18_loading_raster=1;
        JnbAudioFill();
        m18_loading_raster=0;
    }
}

void JnbAudioCoproc(uint8_t ev,uint8_t arg){
#if defined(__AVR__) && JNB_UZENET
    if(!jnb_music_available)return;
    AudioState s;load_state(&s);
    if(ev==JNB_AUD_CP_ONLINE_TX){
        cp_poll_tx(&s);
    }else if(ev==JNB_AUD_CP_ONLINE_RX){
        feed_coproc_rx_byte(&s,arg);
    }else{
        uint8_t prev=s.cp_mode;
        cp_reset_ad(&s);
        s.cp_mode=0u;
        if(ev==JNB_AUD_CP_ENTER_COLD){
            if(prev==1u){cp_put_P(jnb_cp_exit,3u);WaitVsync(2);}
        }else if(ev==JNB_AUD_CP_LEAVE_WARM){
            DDRD&=(uint8_t)~_BV(PD3);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
            s.cp_mode=1u;s.online_init=1u;
        }else if(ev==JNB_AUD_CP_ONLINE_RDY || cp_enter_at()){
            s.cp_mode=(ev==JNB_AUD_CP_ONLINE_RDY)?2u:1u;
            s.online_init=1u;
        }
    }
    save_state(&s);
#else
    (void)ev;(void)arg;
#endif
}
