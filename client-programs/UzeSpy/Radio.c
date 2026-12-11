#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>

#include "spiram.h"
#include "Network.h"
#include "Radio.h"

/*
 * Embedded UzeNet Radio subsystem for UzeSpy.
 *
 * Tunnel 0 remains chat.  Tunnel 1 is the radio sidecar.  The radio client
 * deliberately has no ESP/UzeNet login code of its own: it shares UzeSpy's
 * existing room connection and only consumes/sends tunnel-1 frames.
 *
 * All radio bulk state lives in SPI RAM bank 1 so bank 0 remains exclusively
 * available to UzeSpy/Network.c.  This makes 128K SPI RAM the minimum for the
 * combined build.
 */

#define RADIO_BANK_SAMPLES       262u
#define RADIO_JITTER_BYTES       32768u
#define RADIO_JITTER_MASK        (RADIO_JITTER_BYTES - 1u)
#define RADIO_PREBUFFER_SAMPLES  (RADIO_BANK_SAMPLES * 3u)

#define RADIO_STATION_BASE       0x8000u
#define RADIO_FAVORITE_BASE      0x8800u
#define RADIO_STATUS_BASE        0x8C00u
#define RADIO_STATUS_BYTES       64u
#define RADIO_METADATA_BASE      0x8C40u
#define RADIO_METADATA_BYTES     80u
#define RADIO_CURRENT_BASE       0x8CA0u
#define RADIO_PENDING_BASE       0x8CE0u
#define RADIO_PENDING_BYTES      64u

#define UR_MAX_AUDIO_SAMPLES     240u
#define UR_AUDIO_HEADER          5u
#define UR_MAX_PAYLOAD           80u
#define UR_MSG_AUDIO             ((u8)'A')
#define UR_MSG_STATUS            ((u8)'S')
#define UR_MSG_METADATA          ((u8)'M')
#define UR_MSG_RESULT            ((u8)'R')
#define UR_MSG_RESULT_END        ((u8)'L')
#define UR_MSG_FAVORITE          ((u8)'F')
#define UR_MSG_FAVORITE_END      ((u8)'E')
#define UR_STATUS_ERROR          1u
#define UR_STATUS_IDLE           3u
#define RADIO_KEEPALIVE_FRAMES   240u

#if ((RADIO_JITTER_BYTES & (RADIO_JITTER_BYTES - 1u)) != 0)
#error RADIO_JITTER_BYTES must be a power of two
#endif

#if MIX_BANK_SIZE != RADIO_BANK_SAMPLES
#error UzeSpy Radio requires the standard 262-sample Uzebox audio bank
#endif

#if (RADIO_STATION_BASE + (US_RADIO_SEARCH_MAX_RESULTS * US_RADIO_ENTRY_BYTES)) > RADIO_FAVORITE_BASE
#error UzeSpy Radio search entries overlap favorites
#endif

#if (RADIO_FAVORITE_BASE + (US_RADIO_FAVORITE_MAX * US_RADIO_ENTRY_BYTES)) > RADIO_STATUS_BASE
#error UzeSpy Radio favorites overlap status storage
#endif

extern volatile u8 mix_buf[];
extern volatile u8 mix_bank;

static u16 jitter_head;
static u16 jitter_tail;
static u16 jitter_count;
static u16 underruns;
static u16 packet_drops;
static u8 last_safe_bank = 0xffu;
static u8 playback_started;
static u8 streaming_requested;
static u8 paused;
static u8 available;
static u8 search_count;
static u8 favorite_count;
static u8 selected;
static u8 list_mode = US_RADIO_LIST_FAVORITES;
static u8 pending_len;
static u8 net_seen;
static u8 keepalive_frames;

/* The v5 payload has a 5-byte header and at most 75 encoded bytes. Header
 * fields live in registers/stack so this also remains the updater's >=64-byte
 * scratch without allocating a second packet or decoded PCM array. */
static u8 workbuf[75];

static void text_clear(u16 base, u8 bytes)
{
    SpiRamSeqWriteStart(US_RADIO_BANK, base);
    while(bytes--) SpiRamSeqWriteU8(0u);
    SpiRamSeqWriteEnd();
}

static void text_set_P(u16 base, u8 bytes, const char *p)
{
    if(!bytes) return;
    u8 i = 0u;
    SpiRamSeqWriteStart(US_RADIO_BANK, base);
    while(i + 1u < bytes){
        u8 c = pgm_read_byte(p++);
        SpiRamSeqWriteU8(c);
        ++i;
        if(!c){
            while(i < bytes){ SpiRamSeqWriteU8(0u); ++i; }
            SpiRamSeqWriteEnd();
            return;
        }
    }
    SpiRamSeqWriteU8(0u);
    ++i;
    while(i < bytes){ SpiRamSeqWriteU8(0u); ++i; }
    SpiRamSeqWriteEnd();
}

static void text_set_from_net(u16 base, u8 bytes, u16 src, u8 skip, u8 len)
{
    if(skip > len) skip = len;
    len = (u8)(len - skip);
    if(len >= bytes) len = (u8)(bytes - 1u);
    for(u8 i = 0u; i < len; ++i)
        SpiRamWriteU8(US_RADIO_BANK, (u16)(base + i),
                      SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + skip + i)));
    SpiRamWriteU8(US_RADIO_BANK, (u16)(base + len), 0u);
}

static void copy_text(u16 base, char *dst, u8 cap)
{
    if(!dst || !cap) return;
    u8 i = 0u;
    while(i + 1u < cap){
        u8 c = SpiRamReadU8(US_RADIO_BANK, (u16)(base + i));
        dst[i++] = (char)c;
        if(!c) return;
    }
    dst[i] = 0;
}

static u16 entry_base(u8 mode, u8 index)
{
    u16 base = (mode == US_RADIO_LIST_FAVORITES) ? RADIO_FAVORITE_BASE : RADIO_STATION_BASE;
    return (u16)(base + ((u16)index * US_RADIO_ENTRY_BYTES));
}

static void store_entry(u8 mode, u8 index, u16 src, u8 skip, u8 len)
{
    u8 max = (mode == US_RADIO_LIST_FAVORITES) ? US_RADIO_FAVORITE_MAX : US_RADIO_SEARCH_MAX_RESULTS;
    if(index >= max) return;
    text_set_from_net(entry_base(mode, index), US_RADIO_ENTRY_BYTES, src, skip, len);
}

static void copy_selected_to_current(void)
{
    u16 src = entry_base(list_mode, selected);
    SpiRamReadInto(US_RADIO_BANK, src, workbuf, US_RADIO_ENTRY_BYTES);
    workbuf[US_RADIO_ENTRY_BYTES - 1u] = 0u;
    SpiRamWriteFrom(US_RADIO_BANK, RADIO_CURRENT_BASE, workbuf, US_RADIO_ENTRY_BYTES);
}

static void jitter_reset(void)
{
    jitter_head = 0u;
    jitter_tail = 0u;
    jitter_count = 0u;
    playback_started = 0u;
}

static u8 queue_bytes(const u8 *data, u8 len)
{
    if(!available || !len || len > RADIO_PENDING_BYTES) return 0u;
    if(pending_len){
        text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, PSTR("NETWORK BUSY - RETRY"));
        return 0u;
    }
    SpiRamWriteFrom(US_RADIO_BANK, RADIO_PENDING_BASE, (void *)data, len);
    pending_len = len;
    return 1u;
}

static u8 queue_P(const char *p)
{
    u8 n = 0u;
    while(n < RADIO_PENDING_BYTES){
        u8 c = pgm_read_byte(p++);
        if(!c) break;
        workbuf[n++] = c;
    }
    return queue_bytes(workbuf, n);
}

static void append_u8_decimal(u8 *buf, u8 *n, u8 value)
{
    if(value >= 100u) buf[(*n)++] = (u8)('0' + (value / 100u));
    if(value >= 10u) buf[(*n)++] = (u8)('0' + ((value / 10u) % 10u));
    buf[(*n)++] = (u8)('0' + (value % 10u));
}

static u8 queue_index_P(const char *prefix, u8 index)
{
    u8 n = 0u;
    while(n < (u8)(RADIO_PENDING_BYTES - 4u)){
        u8 c = pgm_read_byte(prefix++);
        if(!c) break;
        workbuf[n++] = c;
    }
    append_u8_decimal(workbuf, &n, index);
    return queue_bytes(workbuf, n);
}

/* Stop is the one command allowed to replace an unsent command.  Otherwise a
 * locally cancelled Play/Search could still reach the server after the UI has
 * gone idle and leave an unwanted stream consuming the room connection. */
static void queue_stop(void)
{
    if(!available || !Uzenet_IsNetReady()){
        pending_len = 0u;
        return;
    }
    workbuf[0] = 'S';
    workbuf[1] = 't';
    workbuf[2] = 'o';
    workbuf[3] = 'p';
    SpiRamWriteFrom(US_RADIO_BANK, RADIO_PENDING_BASE, workbuf, 4u);
    pending_len = 4u;
}

/* Protocol v5: independently synchronized 1/2/3/4-bit adaptive PCM.
 * Arithmetic matches the server codec, including rounding and saturation. */
static void accept_audio(u16 src, u8 len)
{
    if(!available || net_seen != 2u || !streaming_requested || paused) return;
    if(len < UR_AUDIO_HEADER || len > UR_MAX_PAYLOAD){ ++packet_drops; return; }
    u8 samples = SpiRamReadU8(UN_SPIRAM_BANK, src+1u);
    u8 bits = SpiRamReadU8(UN_SPIRAM_BANK, src+2u);
    u8 accum = SpiRamReadU8(UN_SPIRAM_BANK, src+3u);
    u8 slope = SpiRamReadU8(UN_SPIRAM_BANK, src+4u);
    u8 encoded = len - UR_AUDIO_HEADER;
    if(!samples || samples > UR_MAX_AUDIO_SAMPLES || bits < 1u || bits > 4u ||
       (u16)encoded != ((u16)samples * bits + 7u)/8u ||
       slope < 2u || slope > 127u || samples > RADIO_JITTER_BYTES-jitter_count){
        ++packet_drops; return;
    }
    Radio_ServiceAudio();
    SpiRamReadInto(UN_SPIRAM_BANK, src+UR_AUDIO_HEADER, workbuf, encoded);
    u16 packed=0u;
    u8 in=0u, held=0u, sign=0u, run=0u, quiet=0u, staged=0u;
    u8 levels=(u8)(1u<<bits), mask=levels-1u;
    SpiRamSeqWriteStart(US_RADIO_BANK, jitter_head);
    for(u8 out=0u; out<samples; ++out){
        if(held<bits){ packed |= (u16)workbuf[in++]<<held; held+=8u; }
        u8 code=(u8)packed & mask;
        packed >>= bits; held-=bits;
        s16 next;
        if(bits==1u){
            /* The usual low-bandwidth stream needs no signed multiply or
             * variable 16-bit shift per sample on the AVR. */
            u8 delta=(slope+1u)>>1;
            next=code ? (s16)accum+delta : (s16)accum-delta;
        }else{
            s16 numerator=((s16)code*2+1-levels)*slope;
            s16 delta=((numerator<0 ? -numerator : numerator)+(levels>>1))>>bits;
            if(!delta) delta=1;
            next=(s16)accum+(numerator<0 ? -delta : delta);
        }
        accum=next<0 ? 0u : (next>255 ? 255u : (u8)next);
        SpiRamSeqWriteU8(accum);
        if(++jitter_head == RADIO_JITTER_BYTES){
            SpiRamSeqWriteEnd(); jitter_head=0;
            SpiRamSeqWriteStart(US_RADIO_BANK, jitter_head);
        }
        u8 next_sign=code>>(bits-1u);
        if(run && sign==next_sign) ++run; else { sign=next_sign; run=1u; }
        if(++quiet>=4u){ quiet=run=0u; if(slope>2u) --slope; }
        if(run>=2u){ quiet=run=0u; if(slope<127u) ++slope; }
        if(++staged==32u){
            SpiRamSeqWriteEnd(); jitter_count+=staged; staged=0u;
            Radio_ServiceAudio(); Uzenet_ServiceUart();
            SpiRamSeqWriteStart(US_RADIO_BANK,jitter_head);
        }
    }
    SpiRamSeqWriteEnd();
    jitter_count+=staged;
    Radio_ServiceAudio();
}

static void fill_silence_bank(u8 bank)
{
    memset((void *)(mix_buf + (bank ? RADIO_BANK_SAMPLES : 0u)), 0x80, RADIO_BANK_SAMPLES);
}

static void jitter_read_bank(u8 bank)
{
    u8 *dst = (u8 *)(mix_buf + (bank ? RADIO_BANK_SAMPLES : 0u));
    u16 first = (u16)(RADIO_JITTER_BYTES - jitter_tail);
    if(first > RADIO_BANK_SAMPLES) first = RADIO_BANK_SAMPLES;
    SpiRamReadInto(US_RADIO_BANK, jitter_tail, dst, first);
    if(first < RADIO_BANK_SAMPLES)
        SpiRamReadInto(US_RADIO_BANK, 0u, dst + first, (u16)(RADIO_BANK_SAMPLES - first));
    jitter_tail = (u16)((jitter_tail + RADIO_BANK_SAMPLES) & RADIO_JITTER_MASK);
    jitter_count = (u16)(jitter_count - RADIO_BANK_SAMPLES);
}

void Radio_ServiceAudio(void)
{
    if(!available) return;
    u8 safe = mix_bank;
    if(safe == last_safe_bank) return;
    last_safe_bank = safe;

    if(paused || !streaming_requested){ fill_silence_bank(safe); return; }
    if(!playback_started){
        if(jitter_count >= RADIO_PREBUFFER_SAMPLES) playback_started = 1u;
        else { fill_silence_bank(safe); return; }
    }
    if(jitter_count < RADIO_BANK_SAMPLES){
        ++underruns;
        playback_started = 0u;
        fill_silence_bank(safe);
        return;
    }
    jitter_read_bank(safe);
}

void Radio_OnTunnelFrameSpi(u16 src, u8 len)
{
    if(!available || !len) return;
    u8 op = SpiRamReadU8(UN_SPIRAM_BANK, src);

    if(op == 'V'){
        static const u8 expected[8] PROGMEM = {'V',5,5,80,0xff,3,1,4};
        u8 valid=(len==8u);
        for(u8 i=0; valid && i<8u; ++i)
            if(SpiRamReadU8(UN_SPIRAM_BANK,src+i)!=pgm_read_byte(expected+i)) valid=0;
        net_seen=valid ? 2u : 3u;
        keepalive_frames=0u;
        if(valid){ if(!pending_len) Radio_RequestFavorites(); }
        else { streaming_requested=0u; jitter_reset(); text_set_P(RADIO_STATUS_BASE,RADIO_STATUS_BYTES,PSTR("RADIO PROTOCOL 5 REQUIRED")); }
        return;
    }
    if(op == 'N'){
        text_set_from_net(RADIO_CURRENT_BASE, US_RADIO_ENTRY_BYTES, src, 1u, len);
        return;
    }
    if(op == UR_MSG_AUDIO){
        accept_audio(src, len);
        return;
    }

    if(op == UR_MSG_STATUS && len >= 2u){
        u8 code = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 1u));
        if(code == 0u && len == 6u &&
           SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 2u)) == 'P' &&
           SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 3u)) == 'O' &&
           SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 4u)) == 'N' &&
           SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 5u)) == 'G')
            return;
        text_set_from_net(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, src, 2u, len);
        if(code == UR_STATUS_ERROR || code == UR_STATUS_IDLE){
            streaming_requested = 0u;
            paused = 0u;
            jitter_reset();
        }
        return;
    }

    if(op == UR_MSG_METADATA){
        text_set_from_net(RADIO_METADATA_BASE, RADIO_METADATA_BYTES, src, 1u, len);
        return;
    }

    if(op == UR_MSG_RESULT && len >= 2u){
        u8 index = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 1u));
        store_entry(US_RADIO_LIST_SEARCH, index, src, 2u, len);
        return;
    }
    if(op == UR_MSG_RESULT_END && len == 2u){
        search_count = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 1u));
        if(search_count > US_RADIO_SEARCH_MAX_RESULTS) search_count = US_RADIO_SEARCH_MAX_RESULTS;
        if(list_mode == US_RADIO_LIST_SEARCH && selected >= search_count) selected = 0u;
        return;
    }
    if(op == UR_MSG_FAVORITE && len >= 2u){
        u8 index = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 1u));
        store_entry(US_RADIO_LIST_FAVORITES, index, src, 2u, len);
        return;
    }
    if(op == UR_MSG_FAVORITE_END && len == 2u){
        favorite_count = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 1u));
        if(favorite_count > US_RADIO_FAVORITE_MAX) favorite_count = US_RADIO_FAVORITE_MAX;
        if(list_mode == US_RADIO_LIST_FAVORITES && selected >= favorite_count) selected = 0u;
    }
}

void Radio_Init(u8 spi_banks)
{
    available = (spi_banks >= 2u) ? 1u : 0u;
    jitter_reset();
    underruns = packet_drops = 0u;
    last_safe_bank = 0xffu;
    streaming_requested = paused = 0u;
    search_count = favorite_count = selected = 0u;
    list_mode = US_RADIO_LIST_FAVORITES;
    pending_len = net_seen = keepalive_frames = 0u;

    if(available){
        /* Entries span more than 255 bytes in total, so clear them one at a time. */
        for(u8 i = 0u; i < US_RADIO_SEARCH_MAX_RESULTS; ++i)
            text_clear(entry_base(US_RADIO_LIST_SEARCH, i), US_RADIO_ENTRY_BYTES);
        for(u8 i = 0u; i < US_RADIO_FAVORITE_MAX; ++i)
            text_clear(entry_base(US_RADIO_LIST_FAVORITES, i), US_RADIO_ENTRY_BYTES);
        text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, PSTR("WAITING FOR UZENET"));
        text_clear(RADIO_METADATA_BASE, RADIO_METADATA_BYTES);
        text_clear(RADIO_CURRENT_BASE, US_RADIO_ENTRY_BYTES);
        fill_silence_bank(0u);
        fill_silence_bank(1u);
    }
}

void Radio_Tick(void)
{
    if(!available) return;

    if(!Uzenet_IsNetReady()){
        if(net_seen){
            net_seen = 0u;
            pending_len = 0u;
            keepalive_frames = 0u;
            streaming_requested = 0u;
            paused = 0u;
            jitter_reset();
            text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, PSTR("WAITING FOR UZENET"));
        }
        return;
    }

    if(net_seen != 2u){
        if(net_seen==3u) return; /* incompatible peer; show the error */
        if(!net_seen){
            memcpy_P(workbuf, PSTR("Hello 5 03FF"), 12u);
            if(Uzenet_TrySendTunnelFrame(US_TUNNEL_RADIO,workbuf,12u)){
                net_seen=1u; keepalive_frames=0u;
            }
        }else if(++keepalive_frames>=RADIO_KEEPALIVE_FRAMES){
            net_seen=0u;
            text_set_P(RADIO_STATUS_BASE,RADIO_STATUS_BYTES,PSTR("RADIO NOT RESPONDING - RETRYING"));
        }
        return;
    }

    if(pending_len){
        SpiRamReadInto(US_RADIO_BANK, RADIO_PENDING_BASE, workbuf, pending_len);
        if(Uzenet_TrySendTunnelFrame(US_TUNNEL_RADIO, workbuf, pending_len)){
            pending_len = 0u;
            keepalive_frames = 0u;
        }
        return;
    }

    if(streaming_requested){
        if(++keepalive_frames < 60u) return;
        /* v5 capacity-aware report (12 bytes), once a second. */
        memset(workbuf,0,12u); workbuf[0]='B';
        workbuf[1]=(u8)jitter_count; workbuf[2]=(u8)(jitter_count>>8);
        workbuf[4]=(u8)RADIO_JITTER_BYTES; workbuf[5]=(u8)(RADIO_JITTER_BYTES>>8);
        workbuf[7]=(u8)underruns; workbuf[8]=(u8)(underruns>>8);
        workbuf[9]=(u8)packet_drops; workbuf[10]=(u8)(packet_drops>>8);
        workbuf[11]=playback_started | (paused<<1);
        if(Uzenet_TrySendTunnelFrame(US_TUNNEL_RADIO,workbuf,12u)) keepalive_frames=0u;
        else keepalive_frames=59u;
        return;
    }
    if(++keepalive_frames >= RADIO_KEEPALIVE_FRAMES){
        workbuf[0] = 'P';
        workbuf[1] = 'i';
        workbuf[2] = 'n';
        workbuf[3] = 'g';
        if(Uzenet_TrySendTunnelFrame(US_TUNNEL_RADIO, workbuf, 4u))
            keepalive_frames = 0u;
        else
            keepalive_frames = (u8)(RADIO_KEEPALIVE_FRAMES - 1u);
    }
}

u8 Radio_Available(void){ return available; }
u8 Radio_IsPlaying(void){ return streaming_requested; }
u8 Radio_IsPaused(void){ return paused; }
u8 Radio_ListMode(void){ return list_mode; }
u8 Radio_ListCount(void){ return (list_mode == US_RADIO_LIST_FAVORITES) ? favorite_count : search_count; }
u8 Radio_Selected(void){ return selected; }
u16 Radio_BufferedSamples(void){ return jitter_count; }
u16 Radio_Underruns(void){ return underruns; }
u16 Radio_Drops(void){ return packet_drops; }

void Radio_RequestFavorites(void)
{
    if(!available) return;
    if(!queue_P(PSTR("Favorites"))) return;
    list_mode = US_RADIO_LIST_FAVORITES;
    selected = 0u;
    favorite_count = 0u;
    text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, PSTR("REQUESTING FAVORITES"));
}

void Radio_SearchFromSpi(u8 bank, u16 base, u8 len)
{
    if(!available) return;
    if(!len || len > US_RADIO_SEARCH_MAX) return;
    if(pending_len){ text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, PSTR("NETWORK BUSY - RETRY")); return; }

    u8 n = 0u;
    const char *prefix = PSTR("Search ");
    while(n < (u8)(RADIO_PENDING_BYTES - 1u)){
        u8 c = pgm_read_byte(prefix++);
        if(!c) break;
        workbuf[n++] = c;
    }
    for(u8 i = 0u; i < len && n < RADIO_PENDING_BYTES; ++i)
        workbuf[n++] = SpiRamReadU8(bank, (u16)(base + i));

    if(queue_bytes(workbuf, n)){
        list_mode = US_RADIO_LIST_SEARCH;
        search_count = selected = 0u;
        text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, PSTR("SEARCHING"));
    }
}

void Radio_MoveSelection(s8 delta)
{
    u8 count = Radio_ListCount();
    if(!count) return;
    if(delta < 0) selected = selected ? (u8)(selected - 1u) : (u8)(count - 1u);
    else selected = (u8)((selected + 1u) % count);
}

void Radio_ToggleList(void)
{
    if(list_mode == US_RADIO_LIST_FAVORITES){
        list_mode = US_RADIO_LIST_SEARCH;
        selected = 0u;
        text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES,
                   search_count ? PSTR("SEARCH RESULTS") : PSTR("TYPE A SEARCH BELOW"));
    }else{
        Radio_RequestFavorites();
    }
}

void Radio_ActivateSelection(void)
{
    u8 count = Radio_ListCount();
    if(!available || !count || selected >= count) return;
    if(list_mode == US_RADIO_LIST_FAVORITES){
        if(!queue_index_P(PSTR("PlayFavorite "), selected)) return;
    }else{
        if(!queue_index_P(PSTR("PlayIndex "), selected)) return;
    }
    copy_selected_to_current();
    jitter_reset();
    paused = 0u;
    streaming_requested = 1u;
    text_clear(RADIO_METADATA_BASE, RADIO_METADATA_BYTES);
    text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, PSTR("CONNECTING"));
}

u8 Radio_AddSelectionToFavorites(void)
{
    if(!available || list_mode != US_RADIO_LIST_SEARCH ||
       !search_count || selected >= search_count) return 0u;
    if(!queue_index_P(PSTR("FavoriteAdd "), selected)) return 0u;
    text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, PSTR("SAVING FAVORITE"));
    return 1u;
}

u8 Radio_DeleteSelectedFavorite(void)
{
    if(!available || list_mode != US_RADIO_LIST_FAVORITES ||
       !favorite_count || selected >= favorite_count) return 0u;
    if(!queue_index_P(PSTR("FavoriteDelete "), selected)) return 0u;
    text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, PSTR("DELETING FAVORITE"));
    return 1u;
}

void Radio_TogglePause(void)
{
    if(!streaming_requested) return;
    u8 next = (u8)(paused ^ 1u);
    if(queue_P(next ? PSTR("Pause") : PSTR("Resume"))) paused = next;
}

void Radio_Stop(void)
{
    streaming_requested = paused = 0u;
    jitter_reset();
    queue_stop();
    text_set_P(RADIO_STATUS_BASE, RADIO_STATUS_BYTES, PSTR("STOPPING"));
}

void Radio_OnSuspendedFrameSpi(u16 src,u8 len)
{
    /* Only recognize Stop's acknowledgement; bank 1 already belongs to SD. */
    if(net_seen==4u && len>=2u && SpiRamReadU8(UN_SPIRAM_BANK,src)=='S' &&
       SpiRamReadU8(UN_SPIRAM_BANK,src+1u)==UR_STATUS_IDLE) net_seen=2u;
}

u8 Radio_SuspendForUpdater(void)
{
    /* The updater is about to reuse all of SPI RAM bank 1, including the
     * pending-command slot.  If a station is active, Stop must actually drain
     * through the ESP before the updater starts a blocking SD CRC scan; merely
     * queuing CIPSEND would leave incoming audio able to fill the UART ring. */
    static const u8 stop_cmd[] = "Stop";
    u8 was_streaming = streaming_requested;
    streaming_requested = 0u;
    paused = 0u;
    pending_len = 0u;
    jitter_reset();

    if(!was_streaming || !available || !Uzenet_IsNetReady()) return 1u;

    u8 queued = 0u;
    net_seen=4u;
    for(u8 frame = 0u; frame < 180u; ++frame){
        if(!queued && Uzenet_TxIdle())
            queued = Uzenet_TrySendTunnelFrame(US_TUNNEL_RADIO, stop_cmd, 4u);
        if(queued && net_seen==2u && Uzenet_TxIdle()) return 1u;
        Uzenet_WaitVsyncPump();
        if(!Uzenet_IsNetReady()) return 1u;
    }
    return 0u;
}

u8 *Radio_GetScratch(void)
{
    return workbuf;
}

void Radio_CopyStatus(char *dst, u8 cap){ copy_text(RADIO_STATUS_BASE, dst, cap); }
void Radio_CopyMetadata(char *dst, u8 cap){ copy_text(RADIO_METADATA_BASE, dst, cap); }
void Radio_CopyCurrent(char *dst, u8 cap){ copy_text(RADIO_CURRENT_BASE, dst, cap); }
void Radio_CopyEntry(u8 index, char *dst, u8 cap){ copy_text(entry_base(list_mode, index), dst, cap); }
