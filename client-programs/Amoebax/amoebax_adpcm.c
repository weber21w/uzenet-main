/* Amoebax frontend for MegaBomber's ADPCM4 music / ADPCM2 SFX mixer. */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <pff.h>
#include <spiram.h>
#include "amoebax_sd.h"
#include "amoebax_adpcm.h"
#include "amoebax_render.h"
#include "data/amoebax_audio.h"
#include "scanlineMixer/spiRamAdpcmLayout.h"
#include "scanlineMixer/spiRamAdpcmMixer.h"
#include "amoebax_adpcm_state.h"

typedef struct { u32 offset; u16 count; u8 first[4]; } Segment;
typedef struct { u32 offset; u16 count; u8 first[2]; } Clip;
static const Segment segments[] PROGMEM = AX_AUDIO_MUSIC;
static const Clip clips[] PROGMEM = AX_AUDIO_CLIPS;
static const u8 tracks[][2] PROGMEM = AX_AUDIO_TRACKS;
static u8 track_first, track_end;
static u8 ready, suspended, next_segment, aux_priority;
static u8 snapshot[MBMIX_SNAPSHOT_BYTES], packed_music, packed_sfx, epoch;
static u32 loaded_offset;
static u8 warning_active, warning_music[MBMIX_SFX_FIFO], warning_packed;
static u8 warning_first, warning_end, warning_next;

static u32 music_address(u32 offset) {
    return offset<AX_AUDIO_RESIDENT_BYTES?offset:
           AX_AUDIO_RESIDENT_BYTES+offset-loaded_offset;
}

static void put24(volatile u8 *p, u32 v) { p[0]=v; p[1]=v>>8; p[2]=v>>16; }
static void bus(void) {
    PORTA |= _BV(PA4); DDRA |= _BV(PA4);
    DDRB |= _BV(PB7)|_BV(PB5);
    SPCR = _BV(SPE)|_BV(MSTR); SPSR = _BV(SPI2X);
}
static u8 lock(void) {
    for (;;) {
        u8 e=SpiRamAdpcmWaitQuiescentBoundary(), s=SREG;
        cli();
        if ((GPIOR2 & 15u)==e) return s;
        SREG=s;
    }
}
static void clear(void) {
    memset((void *)&mb_mix,0,sizeof(mb_mix));
    mb_mix.music_accumulator=mb_mix.sfx_accumulator=128;
    GPIOR0=GPIOR1=0;
}
static void arm(u8 index) {
    Segment n;
    memcpy_P(&n,segments+index,sizeof(n));
    put24(mb_mix.music_stream_start,music_address(n.offset));
    mb_mix.music_total_pairs=n.count;
    next_segment=(u8)(index+1u);
    if (next_segment==track_end) next_segment=track_first;
}
/* The stock kernel calls process_music at VSync; the imported mixer routes
 * that hook here. Segment refill pointers are prearmed one segment ahead. */
void MbAdpcmVsyncService(void) {
    if (!ready || suspended) return;
    if (mb_mix.music_boundary_pending) {
        mb_mix.music_boundary_pending=0;
        arm(next_segment);
    }
    if (!mb_mix.sfx_active && !mb_mix.sfx_pending) aux_priority=0;
}
void AX_AdpcmSuspend(void) {
    u8 s;
    if (!ready || suspended) return;
    s=lock();
    memcpy(snapshot,(const void *)&mb_mix,sizeof(snapshot));
    packed_music=GPIOR0; packed_sfx=GPIOR1; epoch=GPIOR2;
    suspended=1; clear(); bus(); SREG=s;
}
void AX_AdpcmResume(void) {
    u8 s;
    if (!ready || !suspended) return;
    bus(); s=SREG; cli();
    memcpy((void *)&mb_mix,snapshot,sizeof(snapshot));
    GPIOR0=packed_music; GPIOR1=packed_sfx; GPIOR2=epoch;
    suspended=0; SREG=s;
}
static u8 load(u32 source, u32 destination, u32 bytes) {
    /* Before the title/game is drawn, the nine compositor RAM tiles are
       unused. Borrow eight as a sector buffer rather than rereading a whole
       SD sector for every 32-byte slice, or reserving another 512 SRAM bytes. */
    u8 *buffer=GetUserRamTile(AX_SD_BG_USER_TILES);
    u32 pos=0;
    WORD got;
    /* The generated audio header records the end of the background bundle. */
    if (pf_open(AX_SD_ROM_FILENAME)!=FR_OK ||
        pf_lseek(AX_SD_DEPENDENCY_OFFSET+AX_AUDIO_BUNDLE_OFFSET+source)!=FR_OK) return 0;
    /* This screen uses only ROM tiles, leaving compositor tiles free for
       the sector buffer. Make the preload visible instead of sitting black. */
    ClearVram();
    AX_DrawText(9u,0u,"LOADING 00% ");
    SetRenderingParameters(FIRST_RENDER_LINE+(FRAME_LINES-7u)/2u,7u);
    EmulatorHint(EMU_HINT_SPEED,1);
    while (pos<bytes) {
        u16 count=(bytes-pos>512u)?512u:(u16)(bytes-pos);
        if (pf_read(buffer,count,&got)!=FR_OK || got!=count) {
            EmulatorHint(EMU_HINT_SPEED,0);
            SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
            return 0;
        }
        u32 address=destination+pos;
        SpiRamWriteFrom((u8)(address>>16),(u16)address,buffer,count);
        pos+=count;
        if ((pos & 32767UL)==0u || pos==bytes) {
            u8 percent=(u8)((pos*100UL)/bytes);
            char label[5];
            if (percent==100u) memcpy(label,"100%",5);
            else {
                label[0]=(char)('0'+percent/10u);
                label[1]=(char)('0'+percent%10u);
                label[2]='%'; label[3]=' '; label[4]=0;
            }
            AX_DrawText(17u,0u,label);
        }
    }
    EmulatorHint(EMU_HINT_SPEED,0);
    SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
    return 1;
}
void AX_AdpcmInit(void) {
    u8 banks;
    ready=0;
    if (!AX_SDReady()) return;
    bus(); banks=SpiRamInitGetSize();
    if ((u32)banks*65536UL < AX_AUDIO_RAM_BYTES) return;
    if (!load(0,0,AX_AUDIO_RESIDENT_BYTES)) return;
    ready=1;
    AX_AdpcmMusic(AX_AUDIO_TRACK_TITLE);
}
/* Caller owns the mixer boundary. Preserve the independent SFX stream. */
static void start(u8 track) {
    Segment first;
    memset((void *)&mb_mix,0,MBMIX_SFX_FIFO);
    mb_mix.music_accumulator=128;
    track_first=pgm_read_byte(&tracks[track][0]);
    track_end=pgm_read_byte(&tracks[track][1]);
    memcpy_P(&first,segments+track_first,sizeof(first));
    memcpy((void *)mb_mix.music_fifo,first.first,4);
    mb_mix.music_current_end=(first.count==1u);
    put24(mb_mix.music_refill_pos,music_address(first.offset)+4u);
    mb_mix.music_refill_pairs=first.count-1u;
    mb_mix.music_active=1;
    mb_mix.music_loop=(track!=AX_AUDIO_TRACK_ROUND);
    mb_mix.music_volume=255;
    arm(track_first+1u<track_end?track_first+1u:track_first);
    GPIOR0=first.first[0];
    mb_mix.spi_enabled=1;
}
void AX_AdpcmMusic(u8 track) {
    u8 s;
    if (!ready || suspended || track>=sizeof(tracks)/sizeof(tracks[0])) return;
    warning_active=0;
    if (track>=AX_AUDIO_TRACK_TITLE) {
        Segment first,last;
        u8 a=pgm_read_byte(&tracks[track][0]), b=pgm_read_byte(&tracks[track][1]);
        memcpy_P(&first,segments+a,sizeof(first));
        memcpy_P(&last,segments+b-1u,sizeof(last));
        s=lock(); clear(); mb_mix.spi_enabled=0; suspended=1; SREG=s;
        AX_RenderPrepareScratch();
        bus();
        if (!load(first.offset,AX_AUDIO_RESIDENT_BYTES,last.offset+last.count*4UL-first.offset)) {
            suspended=0;
            return;
        }
        loaded_offset=first.offset;
        suspended=0;
    }
    s=lock(); start(track); SREG=s;
}
void AX_AdpcmWarning(u8 danger) {
    u8 s;
    if (!ready || suspended || danger==warning_active) return;
    s=lock();
    if (danger) {
        memcpy(warning_music,(const void *)&mb_mix,MBMIX_SFX_FIFO);
        warning_packed=GPIOR0;
        warning_first=track_first; warning_end=track_end; warning_next=next_segment;
        start(AX_AUDIO_TRACK_WARNING);
    } else {
        memcpy((void *)&mb_mix,warning_music,MBMIX_SFX_FIFO);
        GPIOR0=warning_packed;
        track_first=warning_first; track_end=warning_end; next_segment=warning_next;
    }
    warning_active=danger;
    SREG=s;
}
void AX_AdpcmFx(u8 id, u8 priority, u8 volume) {
    Clip d;
    u8 s;
    if (!ready || suspended || id>=sizeof(clips)/sizeof(clips[0])) return;
    s=lock();
    if ((mb_mix.sfx_active || mb_mix.sfx_pending) && priority<aux_priority) { SREG=s; return; }
    memcpy_P(&d,clips+id,sizeof(d));
    mb_mix.sfx_active=mb_mix.sfx_pending=mb_mix.sfx_volume=0;
    memcpy((void *)mb_mix.sfx_fifo,d.first,2);
    mb_mix.sfx_fifo_valid=0;
    mb_mix.sfx_pair_terminal=mb_mix.sfx_current_end=(d.count==1u);
    mb_mix.sfx_accumulator=128; mb_mix.sfx_adpcm_state=0;
    put24(mb_mix.sfx_refill_pos,d.offset+2u);
    mb_mix.sfx_refill_pairs=d.count-1u;
    mb_mix.sfx_pending_volume=volume;
    mb_mix.sfx_pending=1; aux_priority=priority;
    SREG=s;
}
