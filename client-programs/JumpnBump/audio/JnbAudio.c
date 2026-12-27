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
extern uint8_t jnb_sfx_gain;
#endif
#include "../data/audio/layout.h"

typedef char SfxCacheBeforeNetwork[JNB_SFX_BASE+2*JNB_SFX_BYTES<=0xd000UL?1:-1];
typedef char MenuMapBeforeMusic[JNB_MENU_MAP+46*512UL<=JNB_MUSIC_BASE?1:-1];

/* Compact PROGMEM tables (12 B SFX offsets, 8 B magic). Zero ADPCM! */
static const uint16_t jnb_sfx_off[6] PROGMEM={0x7000u,0x7a00u,0xa6b8u,0xaec6u,0xba6au,0xc6e6u};
static const uint8_t  jnb_magic[8] PROGMEM={'J','N','B','A','U','D','0','6'};

uint8_t jnb_ram_banks,jnb_music_available,jnb_audio_loaded;
uint8_t jnb_asset_error;
volatile uint8_t jnb_audio_ring[256];
volatile uint8_t jnb_audio_write,jnb_audio_decode_state,jnb_audio_underruns;
static volatile uint8_t effect_request=255,effect_gain=96,song_request=255;
static uint8_t service_busy,sfx_active;
extern volatile uint8_t m18_loading_raster;

static __attribute__((noinline)) void ring_fill(uint8_t i,uint8_t n,uint8_t v){
    do{jnb_audio_ring[i++]=v;}while(--n);
}

/* Persistent audio + ESP8266 UZMOD state in SPI RAM (0 B AVR .bss). */
typedef struct {
    uint8_t  song,cp_mode; /* cp_mode: 0=off, 1=offline 1.79M coproc, 2=online PA7 mux */
    uint8_t  inflight,cp_age,rx_rem,rx_pcm_rem,online_init,rx_in7e;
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
#ifndef F_CPU
#define F_CPU 28636360UL
#endif
#include <util/atomic.h>
#include <util/delay.h>
extern u8 um_write(u8);
extern u8 UartUnreadCount(void);
extern s16 UartReadChar(void);
extern void InitUartRxBuffer(void);
extern void InitUartTxBuffer(void);
extern volatile u8 uart_rx_buf[64],uart_rx_head,uart_rx_tail;
extern volatile u8 uart_tx_head,uart_tx_tail;
extern u16 GetVsyncCounter(void);
extern void WaitVsync(int);
extern void JnbNetSetBaud(u8 ubrr);
extern u8 JnbPrepLinesLeft(void);

#define JNB_CP_UBRR_1790K 1u

/* APU_CONFIG(30) + MOD_LOAD hdr(10) — 0xA5 NO_ACK|NO_CRC, lossless 15,734 Hz MONO_U8 (zero ADPCM!). */
static const uint8_t jnb_apu_start[40] PROGMEM={
    0xA5u,0x78u,0u,5u,24u,0u, 4u,2u,0u,1u, 0u,0u,0u,0u, 0u,0u,0u,0u, 60u,0u,230u,
    0u,0u,0u,0u, 0u,0u,0u,0u, 0u,
    0xA5u,0x79u,0u,5u,12u,0u, 0x11u,7u,0u,0u
};
/* CRC-8 binary COPROC_CMD_PING open v2:
 * baud=1,769,471 (0x001AFFFF -> ESP8266 divider 45 = 1,777,778 bps, -0.67% err, ZERO 0x1B BL6 clash!),
 * ARENA_RANGE(1,4)=0x0401, flags=ARENA_RANGE|AUTO_BORROW|SHORT_ACK (0x0E). */
static const uint8_t jnb_cp_open[15] PROGMEM={
    0xA5u,0x01u,0x00u,0x00u,0x08u,0x00u,
    0xFFu,0xFFu,0x1Au,0x00u,0x01u,0x04u,0x0Eu,0x00u,0xBDu
};
/* Enable PA7 hardware TX flow-gating (0xA5 NO_ACK|NO_CRC, PA7 LOW=ready, HIGH=pause). */
static const uint8_t jnb_pa7_gate[10] PROGMEM={0xA5u,0x15u,0u,5u,4u,0u,0u,8u,0u,0u};
static const uint8_t jnb_fslot_hdr[6] PROGMEM={0xA5u,0x53u,0u,4u,20u,0u};
static const uint8_t jnb_fslot_tail[19] PROGMEM={
    0u,0u,0u,
    'J','N','B','M','O','D','0','1',
    (uint8_t)JNB_UZMOD_BYTES,(uint8_t)(JNB_UZMOD_BYTES>>8),
    (uint8_t)(JNB_UZMOD_BYTES>>16),(uint8_t)(JNB_UZMOD_BYTES>>24),
    (uint8_t)JNB_UZMOD_CRC32,(uint8_t)(JNB_UZMOD_CRC32>>8),
    (uint8_t)(JNB_UZMOD_CRC32>>16),(uint8_t)(JNB_UZMOD_CRC32>>24)
};
static const uint8_t jnb_fw_hdr[6] PROGMEM={0xA5u,0x51u,0u,4u,8u,2u};
static const uint8_t jnb_apu_ren[6] PROGMEM={0xA6u,0x7Au,4u,0u,0xFFu,0u};
static const uint8_t jnb_cp_exit[3] PROGMEM={0xA6u,0xFFu,0u};
static const uint8_t jnb_song_hdr[8] PROGMEM={0xA5u,0x79u,0u,5u,6u,0u,0x12u,4u};
static const uint8_t jnb_mod_tail[3] PROGMEM={1u,255u,0u};

/* Open-drain PA7 control: 1 = drive LOW (AVR ready), 0 = Hi-Z HIGH (pause ESP TX). */
static __attribute__((noinline)) void cp_pa7(uint8_t low){
    PORTA&=(uint8_t)~_BV(PA7);
    if(low)DDRA|=_BV(PA7);
    else DDRA&=(uint8_t)~_BV(PA7);
}
/* Direct UDR0 TX (boot, offline 1.79M, and online 1.79M when uart_tx_buf is idle). */
static __attribute__((noinline)) void cp_tx(uint8_t b){
    while(!(UCSR0A&_BV(UDRE0))){}
    UDR0=b;
}
static __attribute__((noinline)) void cp_tx_P(const uint8_t *p,uint8_t n){
    while(n--)cp_tx(pgm_read_byte(p++));
}
static __attribute__((noinline)) void cp_tx_page(uint16_t pg){
    cp_tx(0u);cp_tx((uint8_t)pg);cp_tx((uint8_t)(pg>>8));cp_tx(0u);
}
/* VBlank-safe direct UDR0 RX for boot (9600 open or 1.79M PA7-gated flash erase/write). */
static __attribute__((noinline)) int16_t cp_rx_boot(void){
    uint8_t t0=(uint8_t)GetVsyncCounter();
    while((uint8_t)((uint8_t)GetVsyncCounter()-t0)<45u){
        if(UCSR0A&_BV(RXC0))goto got;
        if(JnbPrepLinesLeft()<16u){
            cp_pa7(0u);
            uint8_t k=0u;
            do{if(UCSR0A&_BV(RXC0))goto got;}while(--k);
            WaitVsync(1);
            cp_pa7(1u);
        }
    }
    return -1;
got:
    return (int16_t)UDR0;
}
/* Universal 3 ms PD1 UART BREAK + binary COPROC_CMD_PING open v2 -> 1,789,772 bps + PA7 TX_GATE. */
static __attribute__((noinline)) uint8_t cp_enter_at(void){
    UCSR0B=0u;PORTD&=(uint8_t)~_BV(PD1);DDRD|=_BV(PD1);
    _delay_ms(3);
    JnbNetSetBaud(0u);GPIOR2=0u;
    WaitVsync(1);
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    cp_tx_P(jnb_cp_open,sizeof jnb_cp_open);
    uint8_t seen=0,ok=0;
    for(;;){
        int16_t c=cp_rx_boot();
        if(c<0)break;
        if((uint8_t)c==0x81u && seen){(void)cp_rx_boot();ok=1;break;}
        seen=((uint8_t)c==0xA6u);
    }
    cp_pa7(0u);
    if(ok){WaitVsync(1);JnbNetSetBaud(JNB_CP_UBRR_1790K);cp_tx_P(jnb_pa7_gate,sizeof jnb_pa7_gate);}
    else UCSR0B=0;
    return ok;
}
static __attribute__((noinline)) uint8_t cp_read_n(uint8_t n){
    uint8_t *dst=rcproam_vm_ram_tiles+768;
    while(n--){int16_t v=cp_rx_boot();if(v<0)return 0;*dst++=(uint8_t)v;}
    return 1;
}
/* Receives a framed 0xA5 NO_CRC reply during boot into rcproam_vm_ram_tiles+768 (0 B stack). */
static __attribute__((noinline)) uint8_t cp_recv_a5(uint8_t expect_op){
    uint8_t *dst=rcproam_vm_ram_tiles+768;
    uint8_t ok=0;
    cp_pa7(1u);
    for(;;){
        int16_t c=cp_rx_boot();
        if(c<0)break;
        if((uint8_t)c!=0xA5u)continue;
        if(cp_read_n(5u) && dst[0]==expect_op)ok=cp_read_n(dst[3]);
        break;
    }
    cp_pa7(0u);
    return ok;
}
static __attribute__((noinline)) void cp_send_fslot(uint8_t op){
    cp_tx_P(jnb_fslot_hdr,6u);cp_tx(op);cp_tx_P(jnb_fslot_tail,19u);
}
static __attribute__((noinline)) void cp_poll_tx(AudioState *s){
    if(uart_tx_head!=uart_tx_tail)return;
    uint8_t now=(uint8_t)GetVsyncCounter();
    if(s->inflight && (uint8_t)(now-s->cp_age)>=4u){s->inflight=0u;jnb_audio_decode_state=0u;}
    if(s->online_init){
        cp_tx_P(jnb_apu_start,sizeof jnb_apu_start);
        cp_tx_page(s->mod_page);
        cp_tx(s->song);cp_tx_P(jnb_mod_tail,3u);
        s->online_init=0u;
        return;
    }
    if(song_request<3u){
        if(s->song!=song_request){
            s->song=song_request;
            cp_tx_P(jnb_song_hdr,sizeof jnb_song_hdr);cp_tx(s->song);cp_tx_P(jnb_fslot_tail,3u);
        }
        song_request=255u;
        return;
    }
    uint8_t free_sp=(uint8_t)(GPIOR0-jnb_audio_write-1u);
    if(!s->inflight && free_sp>=32u){
        if(free_sp>240u)free_sp=240u;
        cp_tx_P(jnb_apu_ren,3u);cp_tx(free_sp);cp_tx_P(jnb_apu_ren+3u,3u);
        s->cp_age=now;
        s->inflight=1u;
    }
}
static __attribute__((noinline)) uint8_t cp_sync_uzmod_flash(M18FsState *fs,uint16_t *out_page){
    if(!cp_enter_at())return 0;
    cp_send_fslot(0u);
    if(!cp_recv_a5(0xD1u))goto fail_cp;
    uint8_t *rsp=rcproam_vm_ram_tiles+768;
    uint16_t pg=*(const uint16_t *)(const void *)(rsp+5);
    *out_page=pg;
    if(rsp[0]==1u)return 1;
    if(rsp[0]!=2u)goto fail_cp;
    for(uint8_t sec=0;sec<JNB_UZMOD_SECTORS;sec++){
        if(M18FSNextSector(fs) || M18FSReadSector(fs))goto fail_cp;
        cp_tx_P(jnb_fw_hdr,6u);
        cp_tx_page(pg);
        cp_tx_page(2u);
        {uint8_t *p=rcproam_vm_ram_tiles;uint16_t n=512u;do{cp_tx(*p++);}while(--n);}
        if(!cp_recv_a5(0x82u))goto fail_cp;
        pg+=2u;
        jnb_audio_ring[84u+sec]=0x07;
    }
    cp_send_fslot(1u);
    if(!cp_recv_a5(0xD1u) || rsp[0]!=5u)goto fail_cp;
    return 1;
fail_cp:
    cp_tx_P(jnb_cp_exit,3u);UCSR0B=0;
    return 0;
}
#endif

static __attribute__((noinline)) void mix_sfx_wrap(AudioState *s,uint8_t wr,uint8_t n){
    while(n && s->sfx_cur!=s->sfx_end){
        uint8_t chunk=n,room=(uint8_t)(0u-wr);
        if(room && chunk>room)chunk=room;
        uint16_t rem=s->sfx_end-s->sfx_cur;
        if(!(rem>>8) && chunk>(uint8_t)rem)chunk=(uint8_t)rem;
        SpiRamSeqReadStart(0u,s->sfx_cur);
#if defined(__AVR__) && M18_ASM_BLIT
        JnbMixSfxSamples(jnb_audio_ring+wr,chunk);
#else
        for(uint8_t i=0;i<chunk;i++){
            int16_t mix=(int16_t)jnb_audio_ring[(uint8_t)(wr+i)]+((int16_t)SpiRamSeqReadU8()-128)*3/4;
            if(mix<0)mix=0;
            if(mix>255)mix=255;
            jnb_audio_ring[(uint8_t)(wr+i)]=(uint8_t)mix;
        }
#endif
        SpiRamSeqReadEnd();
        s->sfx_cur+=chunk;wr=(uint8_t)(wr+chunk);n=(uint8_t)(n-chunk);
    }
    sfx_active=(s->sfx_cur!=s->sfx_end);
}

static void select_sfx(AudioState *s,uint8_t id){
    s->sfx_cur=pgm_read_word(jnb_sfx_off+id);
    s->sfx_end=pgm_read_word(jnb_sfx_off+id+1u);
    sfx_active=1u;
#if defined(__AVR__) && M18_ASM_BLIT
    jnb_sfx_gain=effect_gain;
#endif
}

#if defined(__AVR__) && JNB_UZENET
/* Unified 1.79M PA7 VBlank burst collector (offline + online, zero SPI while PA7 is LOW).
 * Routes 0xA6 0xF0 lossless 15,734 Hz MONO_U8 directly into jnb_audio_ring and 0x7E into uart_rx_buf. */
static __attribute__((noinline)) void cp_burst_rx(AudioState *s){
    if(GPIOR2 || JnbPrepLinesLeft()<20u)return;
    uint8_t start_wr=jnb_audio_write,wr=start_wr,max_wr=(uint8_t)(GPIOR0-1u);
    uint8_t head=uart_rx_head,pa7=1u;
    uint16_t wait=4800u;
    cp_pa7(1u);
    for(;;){
        if(!pa7 || (((uint8_t)(uart_rx_tail-head-1u)&48u) && JnbPrepLinesLeft()>=16u)){
            uint16_t u=wait;
            do{if(UCSR0A&_BV(RXC0))goto have_b;}while(--u);
        }
        if(!pa7)break;
        cp_pa7(0u);pa7=0u;wait=256u;continue;
    have_b:;
        wait=1024u;
        uint8_t b=UDR0,st=jnb_audio_decode_state;
        if(!s->cp_mode || (!st && (b!=0xA6u || s->rx_in7e))){
            if(s->cp_mode!=1u){
                if(b==0x7Eu)s->rx_in7e^=1u;
                uint8_t next=(uint8_t)((head+1u)&63u);
                if(next!=uart_rx_tail){uart_rx_buf[head]=b;head=next;}
            }
            continue;
        }
        if(!st){st=1u;}
        else if(st==1u){s->rx_pcm_rem=(b==0xF0u);st=2u;}
        else if(st==2u){
            s->rx_rem=b;
            s->rx_pcm_rem=(s->rx_pcm_rem && b>4u)?(uint8_t)(b-4u):0u;
            st=b?3u:0u;
        }else{
            if(s->rx_rem<=s->rx_pcm_rem && wr!=max_wr)jnb_audio_ring[wr++]=b;
            if(--s->rx_rem==0u){
                st=0u;
                if(s->rx_pcm_rem){
                    s->inflight=0u;
                    if(s->cp_mode==1u){jnb_audio_decode_state=0u;break;}
                }
            }
        }
        jnb_audio_decode_state=st;
    }
    cp_pa7(0u);
    uart_rx_head=head;
    uint8_t got=(uint8_t)(wr-start_wr);
    if(got){
        mix_sfx_wrap(s,start_wr,got);
        jnb_audio_write=wr;
    }
}
#endif

uint8_t JnbLoadAssets(uint16_t row_base,uint16_t row_bytes){
    jnb_asset_error=0;
    ring_fill(0u,240u,255u);
    M18BootFsSharedSpiIdle();jnb_ram_banks=SpiRamInitGetSize();
    if(jnb_ram_banks<2)goto fail;
    jnb_music_available=0;
    uint8_t *b=rcproam_vm_ram_tiles;
    M18FsState *fs=(M18FsState *)(void *)(b+512);
    if(!M18BootFsMount(fs) || !M18BootFsOpenSelf(fs) ||
       !M18BootFsSkipSectors(fs,121) || M18FSReadSector(fs))goto fail;
    for(uint8_t i=0;i<8u;i++)if(b[i]!=pgm_read_byte(jnb_magic+i))goto fail;
    uint8_t bank=0;
    uint16_t addr=0,sum=0;
    const uint8_t sectors=(uint8_t)(114u+JNB_SFX_PCM_SECTORS);
    for(uint8_t sector=0;sector<sectors;sector++){
        if(M18FSNextSector(fs) || M18FSReadSector(fs))goto fail;
        {uint8_t *p=b;uint16_t n=512u;do{sum+=*p++;}while(--n);}
        if(sector<92u){
            uint16_t *w=(uint16_t *)(void *)b;
            uint8_t i=0,lim=(sector==45u || sector==91u)?96u:0u;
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
        jnb_audio_ring[sector]=0x07;
    }
    if(sum!=(uint16_t)(JNB_MAP_SUM+JNB_MENU_SUM+JNB_FOREGROUND_SUM+JNB_SFX_PCM_SUM))goto fail;

    AudioState *s=(AudioState *)(void *)(b+800);
    memset(s,0,sizeof *s);
#if defined(__AVR__) && JNB_UZENET
    if(cp_sync_uzmod_flash(fs,&s->mod_page))jnb_music_available=1;
#endif
    jnb_audio_decode_state=0;
    ring_fill(120u,120u,0x07u);
    M18BootFsSpiRamEarlySetup();
    s->cp_mode=jnb_music_available;
    s->online_init=jnb_music_available;
    save_state(s);

    SpiRamReadInto(0u,32u*704u,b,704u);
    SpiRamWriteFrom(0u,(uint16_t)(JNB_MAP_BACKUP+3u*704u),b,704u);
#if defined(__AVR__) && M18_ASM_BLIT
    JnbBuildEdgeCache(b);
#endif
    return 1;
fail:
    jnb_asset_error=1u;
    return 0;
}

void JnbAudioInit(void){
    ring_fill(0u,0u,0x80u);
    GPIOR1=128;if(jnb_music_available)jnb_audio_write=192u;
    jnb_audio_loaded=1;
    JnbAudioFill();
}

void JnbAudioSfx(uint8_t arg){
    uint8_t id=arg&7u,g=arg&0xF8u;
    if(id>=5u || (!id && g && sfx_active))return;
    if(effect_request==255u || id==2u || (effect_request!=2u && id>=3u)){
        effect_request=id;
        effect_gain=g?g:96u;
    }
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
            if(s->inflight && JnbPrepLinesLeft()<90u)cp_burst_rx(s);
            cp_poll_tx(s);
        }
        target=32u;
    }
#endif
    uint8_t wr=jnb_audio_write,buffered=(uint8_t)(wr-GPIOR0);
    if(buffered<target){
        uint8_t start=wr,need=(uint8_t)(target-buffered);
        ring_fill(wr,need,128u);
        mix_sfx_wrap(s,start,need);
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

typedef char CoprocEventOrder[(JNB_AUD_CP_ONLINE_RDY<JNB_AUD_CP_LEAVE_COLD && JNB_AUD_CP_LEAVE_WARM<JNB_AUD_CP_LEAVE_COLD)?1:-1];

void JnbAudioCoproc(uint8_t ev,uint8_t arg){
#if defined(__AVR__) && JNB_UZENET
    AudioState s;
    load_state(&s);
    if(ev==JNB_AUD_CP_BURST_RX){
        cp_burst_rx(&s);
    }else if(!jnb_music_available){
        return;
    }else if(ev==JNB_AUD_CP_ONLINE_TX){
        if(s.cp_mode==2u)cp_poll_tx(&s);
    }else{
        uint8_t prev=s.cp_mode;
        s.inflight=0u;s.rx_in7e=0u;jnb_audio_decode_state=0u;
        s.cp_mode=0u;
        if(ev==JNB_AUD_CP_ENTER_COLD){
            if(prev==1u){cp_tx_P(jnb_cp_exit,3u);WaitVsync(2);}
        }else if(ev<JNB_AUD_CP_LEAVE_COLD?(arg==JNB_CP_UBRR_1790K):cp_enter_at()){
            if(ev==JNB_AUD_CP_LEAVE_WARM)JnbNetSetBaud(JNB_CP_UBRR_1790K);
            s.cp_mode=(ev==JNB_AUD_CP_ONLINE_RDY)?2u:1u;
            s.online_init=1u;
        }
    }
    save_state(&s);
#else
    (void)ev;(void)arg;
#endif
}
