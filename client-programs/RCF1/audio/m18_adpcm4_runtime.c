#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "title_adpcm4.h"
#include "m18_audio_loader.h"
#include "m18_adpcm4_runtime.h"

#define AUDIO_CENTER 128u
#define NO_SEGMENT 0xffu
#define NO_SFX 0xffu

typedef struct {
    uint32_t offset;
    uint16_t quads;
    uint32_t samples;
    uint8_t first0,first1,first2,first3;
} M18AudioSegment;
static const M18AudioSegment m18_segments[M18_AUDIO_SEG_COUNT] PROGMEM={ M18_AUDIO_SEGMENT_INIT };

typedef struct {
    uint32_t offset;
    uint16_t pairs;
    uint32_t samples;
    uint8_t first0,first1;
} M18SfxInfo;
#if M18_AUDIO_SFX_COUNT
static const M18SfxInfo m18_sfx[M18_AUDIO_SFX_COUNT] PROGMEM={ M18_AUDIO_SFX_INIT };
#endif

/* ABI consumed directly by the MegaBomber-derived Mode 18 scanline mixer. */
volatile uint8_t spiram_adpcm_music_fifo[4];
volatile uint8_t spiram_adpcm_music_fifo_valid;
volatile uint8_t spiram_adpcm_music_pair_terminal;
volatile uint8_t spiram_adpcm_music_current_end;
volatile uint8_t spiram_adpcm_music_active;
volatile uint8_t spiram_adpcm_music_loop;
volatile uint8_t spiram_adpcm_music_volume;
volatile uint8_t spiram_adpcm_music_accumulator=128;
volatile uint8_t spiram_adpcm_music_adpcm_state;
volatile uint8_t spiram_adpcm_music_refill_pos[3];
volatile uint16_t spiram_adpcm_music_refill_pairs;
volatile uint8_t spiram_adpcm_music_stream_start[3];
volatile uint16_t spiram_adpcm_music_total_pairs;
volatile uint8_t spiram_adpcm_music_boundary_pending;
volatile uint8_t spiram_adpcm_music_half_valid;
volatile uint8_t spiram_adpcm_music_transition_pending;

volatile uint8_t spiram_adpcm_sfx_fifo[2];
volatile uint8_t spiram_adpcm_sfx_fifo_valid;
volatile uint8_t spiram_adpcm_sfx_pair_terminal;
volatile uint8_t spiram_adpcm_sfx_current_end;
volatile uint8_t spiram_adpcm_sfx_active;
volatile uint8_t spiram_adpcm_sfx_pending;
volatile uint8_t spiram_adpcm_sfx_volume;
volatile uint8_t spiram_adpcm_sfx_pending_volume;
volatile uint8_t spiram_adpcm_sfx_accumulator=128;
volatile uint8_t spiram_adpcm_sfx_adpcm_state;
volatile uint8_t spiram_adpcm_sfx_refill_pos[3];
volatile uint16_t spiram_adpcm_sfx_refill_pairs;

volatile uint8_t spiram_adpcm_spi_enabled;
volatile uint8_t spiram_adpcm_spi_transaction_open;
volatile uint8_t spiram_adpcm_spi_fetch_valid;
extern volatile uint8_t sound_enabled;

static uint8_t g_next_segment=NO_SEGMENT;
static volatile uint8_t g_sfx_request=NO_SFX;
static uint8_t g_ready;

static void put24(volatile uint8_t p[3],uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);}
static void getseg(uint8_t i,M18AudioSegment *s){memcpy_P(s,&m18_segments[i],sizeof(*s));}
#if M18_AUDIO_SFX_COUNT
static void getsfx(uint8_t i,M18SfxInfo *s){memcpy_P(s,&m18_sfx[i],sizeof(*s));}
#endif

static void clear_state(void){
    for(uint8_t i=0;i<4u;i++) spiram_adpcm_music_fifo[i]=0;
    spiram_adpcm_music_fifo_valid=0;spiram_adpcm_music_pair_terminal=0;spiram_adpcm_music_current_end=0;
    spiram_adpcm_music_active=0;spiram_adpcm_music_loop=0;spiram_adpcm_music_volume=0;
    spiram_adpcm_music_accumulator=AUDIO_CENTER;spiram_adpcm_music_adpcm_state=0;
    put24(spiram_adpcm_music_refill_pos,0);spiram_adpcm_music_refill_pairs=0;
    put24(spiram_adpcm_music_stream_start,0);spiram_adpcm_music_total_pairs=0;
    spiram_adpcm_music_boundary_pending=0;spiram_adpcm_music_half_valid=0;spiram_adpcm_music_transition_pending=0;
    spiram_adpcm_sfx_fifo[0]=spiram_adpcm_sfx_fifo[1]=0;spiram_adpcm_sfx_fifo_valid=0;
    spiram_adpcm_sfx_pair_terminal=0;spiram_adpcm_sfx_current_end=0;spiram_adpcm_sfx_active=0;spiram_adpcm_sfx_pending=0;
    spiram_adpcm_sfx_volume=0;spiram_adpcm_sfx_pending_volume=0;spiram_adpcm_sfx_accumulator=AUDIO_CENTER;spiram_adpcm_sfx_adpcm_state=0;
    put24(spiram_adpcm_sfx_refill_pos,0);spiram_adpcm_sfx_refill_pairs=0;
    spiram_adpcm_spi_transaction_open=0;spiram_adpcm_spi_fetch_valid=0;
    g_sfx_request=NO_SFX;
    GPIOR0=0;GPIOR1=0;
}

static uint8_t next_segment(uint8_t cur){return (uint8_t)((cur+1u<M18_AUDIO_SEG_COUNT)?cur+1u:0u);}
static void arm_after(uint8_t cur){
    M18AudioSegment s;
    uint8_t n=next_segment(cur);
    getseg(n,&s);g_next_segment=n;
    spiram_adpcm_music_loop=1;
    put24(spiram_adpcm_music_stream_start,M18_AUDIO_SPI_BASE+s.offset);
    spiram_adpcm_music_total_pairs=s.quads;
}

#if M18_AUDIO_SFX_COUNT
static uint8_t arm_sfx(uint8_t id){
    M18SfxInfo s;
    uint8_t sr;
    getsfx(id,&s);

    /* The decoder also runs on VSync lines. Retire the old effect atomically;
       while neither active nor pending the decoder ignores the cursor and
       pair count, so the rest may be written with interrupts on. If phase 2
       has already opened the old effect's SPI read (next phase is 3), leave
       the request queued: phase 3 would overwrite the new first pair. */
    sr=SREG;cli();
    if((GPIOR2&7u)==3u){SREG=sr;return 0;}
    spiram_adpcm_sfx_active=0;
    spiram_adpcm_sfx_pending=0;
    spiram_adpcm_sfx_volume=0;
    SREG=sr;
    spiram_adpcm_sfx_fifo[0]=s.first0;
    spiram_adpcm_sfx_fifo[1]=s.first1;
    spiram_adpcm_sfx_fifo_valid=0;
    spiram_adpcm_sfx_pair_terminal=(uint8_t)(s.pairs==1u);
    spiram_adpcm_sfx_current_end=spiram_adpcm_sfx_pair_terminal;
    spiram_adpcm_sfx_accumulator=AUDIO_CENTER;
    spiram_adpcm_sfx_adpcm_state=0;
    put24(spiram_adpcm_sfx_refill_pos,M18_AUDIO_SPI_BASE+s.offset+2u);
    spiram_adpcm_sfx_refill_pairs=(uint16_t)(s.pairs-1u);
    spiram_adpcm_sfx_pending_volume=(uint8_t)M18_SFX_VOLUME;
    spiram_adpcm_sfx_pending=1;
    return 1;
}
#endif

void M18AudioInit(void){
    uint8_t sr=SREG;cli();
    clear_state();GPIOR2=0;sound_enabled=1;spiram_adpcm_spi_enabled=1;g_ready=1;
    SREG=sr;
}

void M18AudioStartLoop(void){
    M18AudioSegment s;uint8_t sr;
    if(!g_ready)return;
    getseg(0,&s);sr=SREG;cli();
    spiram_adpcm_spi_enabled=0;clear_state();
    spiram_adpcm_music_fifo[0]=s.first0;spiram_adpcm_music_fifo[1]=s.first1;
    spiram_adpcm_music_fifo[2]=s.first2;spiram_adpcm_music_fifo[3]=s.first3;
    spiram_adpcm_music_accumulator=AUDIO_CENTER;spiram_adpcm_music_adpcm_state=0;
    put24(spiram_adpcm_music_refill_pos,M18_AUDIO_SPI_BASE+s.offset+4u);
    spiram_adpcm_music_refill_pairs=(uint16_t)(s.quads-1u);
    spiram_adpcm_music_current_end=(uint8_t)(s.quads==1u);
    spiram_adpcm_music_active=1;spiram_adpcm_music_volume=240u;
    arm_after(0);GPIOR0=s.first0;spiram_adpcm_spi_enabled=1;
    SREG=sr;
}

void M18AudioStop(void){
    uint8_t sr=SREG;cli();
    spiram_adpcm_music_active=0;spiram_adpcm_music_volume=0;
    spiram_adpcm_sfx_active=0;spiram_adpcm_sfx_pending=0;spiram_adpcm_sfx_volume=0;
    g_sfx_request=NO_SFX;spiram_adpcm_spi_enabled=0;
    SREG=sr;
}
uint8_t M18AudioIsPlaying(void){return spiram_adpcm_music_active;}

uint8_t M18AudioTriggerSfx(uint8_t id){
#if M18_AUDIO_SFX_COUNT
    if(!g_ready || id>=M18_AUDIO_SFX_COUNT)return 0;
    /* One byte is atomic on AVR. The VSync service performs all multi-byte
       state changes, so this API is safe to call from normal game code. */
    g_sfx_request=id;
    return 1;
#else
    (void)id;
    return 0;
#endif
}

uint8_t M18AudioSfxBusy(void){
    return (uint8_t)(g_sfx_request!=NO_SFX || spiram_adpcm_sfx_pending || spiram_adpcm_sfx_active);
}

/* Called once per frame by MixSound(). A music segment boundary is announced
   only after the scanline mixer safely entered that segment. SFX requests are
   also committed here so foreground code never races the HSync decoder's
   24-bit SPI cursor or 16-bit pair count. */
void MbAdpcmVsyncService(void){
    if(!g_ready)return;
    spiram_adpcm_music_volume=spiram_adpcm_music_active?240u:0u;
#if M18_AUDIO_SFX_COUNT
    if(g_sfx_request!=NO_SFX){
        uint8_t id=g_sfx_request;
        if(arm_sfx(id)) g_sfx_request=NO_SFX;
    }
#endif
    if(spiram_adpcm_music_boundary_pending){
        uint8_t entered=g_next_segment;
        spiram_adpcm_music_boundary_pending=0;
        if(entered!=NO_SEGMENT) arm_after(entered);
    }
}
