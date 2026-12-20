#include "WolfAudio.h"
#include "WolfMusic.h"
#include "WolfPak.h"
#include "WolfSpi.h"
#include "WolfNetwork.h"
uint8_t WolfAudio_error;
#if defined(__AVR__) && !defined(HOST_BUILD)
#include <uzebox.h>
#include <avr/pgmspace.h>
#include "WolfAudioGenerated.h"
#if WOLF_AUDIO_MUSIC_BASE + WOLF_AUDIO_MUSIC_MAX_BYTES > (WOLF_SPI_PVS_BANK * 65536UL)
#error "Music allocation overlaps the visibility table"
#endif
#if WOLF_SPI_PVS_BANK * 65536UL + WOLF_SPI_PVS_BYTES > 40UL * 65536UL
#error "Visibility allocation overlaps resident music"
#endif
#if WOLF_AUDIO_VICTORY_BYTES > 5UL * 65536UL || WOLF_AUDIO_ENDLEVEL_BYTES > 5UL * 65536UL
#error "Resident music exceeds its SPI reservation"
#endif
extern uint8_t sound_enabled;

/* MegaBomber codecs with SFA2's SRAM-only scanline consumer, 25 ms rings.
 * Only the producer writes heads; the ISR writes tails. Publish after copying.
 * Keep these sizes in step with Kernel/mixer/wolf_adpcm.s. */
volatile uint8_t audio_music_ring[192], audio_sfx_ring[2][96];
volatile uint8_t audio_music_head, audio_music_tail, audio_sfx_head[2], audio_sfx_tail[2];
volatile uint8_t audio_music_underruns, audio_sfx_underruns[2];
volatile uint8_t audio_music_eof, audio_sfx_eof[2], audio_music_reset_at, audio_music_reset_pending;
volatile uint8_t spiram_adpcm_music_active, spiram_adpcm_music_volume;
volatile uint8_t spiram_adpcm_music_accumulator, spiram_adpcm_music_adpcm_state;
volatile uint8_t spiram_adpcm_music_boundary_pending;
volatile uint8_t spiram_adpcm_sfx_active[2], spiram_adpcm_sfx_volume[2], spiram_adpcm_sfx_pending_volume[2];
volatile uint8_t spiram_adpcm_sfx_accumulator[2], spiram_adpcm_sfx_adpcm_state[2], audio_sfx_packed1;
static uint32_t musicPos, musicLeft, musicBytes, musicLoop, sfxPos[2];
static uint16_t sfxLeft[2];
static uint8_t servicing, loadedSong = 255, sfxLoaded, musicBank;

/* Banks 40..49 are above the current-level PVS. Five banks per resident song. */
static uint8_t WolfAudio_songBank(uint8_t song)
{
    return song == WOLF_AUDIO_VICTORY_SONG ? 45 : song == WOLF_AUDIO_ENDLEVEL_SONG ? 40 : 4;
}

static void readAudio(uint32_t pos, volatile uint8_t *dest, uint8_t count)
{
    /* Raw burst: no recursive producer entry, no SPI accesses in the ISR. */
    WolfSpi_readUnsafe((uint8_t)(pos >> 16), (uint16_t)pos, (void *)dest, count);
}

static uint8_t space(uint8_t head, uint8_t tail, uint8_t size)
{
    return head >= tail ? size - (head - tail) - 1 : tail - head - 1;
}

void WolfAudio_service(void)
{
    uint8_t head, free, n;
    if(servicing || WolfSpi_userTransactionOpen) return;
    servicing = 1;
    head = audio_music_head;
    free = space(head, audio_music_tail, 192);
    while(free && musicLeft)
    {
        n = 192 - head;
        if(n > free) n = free;
        if(n > musicLeft) n = musicLeft;
        readAudio(musicPos, audio_music_ring + head, n);
        head += n;
        if(head == 192) head = 0;
        musicPos += n; musicLeft -= n; free -= n;
        audio_music_head = head;
        if(!musicLeft)
        {
            if(musicLoop == 0xffffffffUL) audio_music_eof = 1;
            else
            {
                musicPos = ((uint32_t)musicBank << 16) + musicLoop;
                musicLeft = musicBytes - musicLoop;
                audio_music_reset_at = head;
                audio_music_reset_pending = 1;
            }
        }
    }
    for(uint8_t i = 0; i < 2; i++)
    {
        head = audio_sfx_head[i];
        free = space(head, audio_sfx_tail[i], 96);
        while(free && sfxLeft[i])
        {
            n = 96 - head;
            if(n > free) n = free;
            if(n > sfxLeft[i]) n = sfxLeft[i];
            readAudio(sfxPos[i], audio_sfx_ring[i] + head, n);
            head += n;
            if(head == 96) head = 0;
            sfxPos[i] += n; sfxLeft[i] -= n; free -= n;
            audio_sfx_head[i] = head;
            if(!sfxLeft[i]) audio_sfx_eof[i] = 1;
        }
    }
    servicing = 0;
}

void WolfAudio_stopSfx(void)
{
    for(uint8_t i = 0; i < 2; i++)
    {
        spiram_adpcm_sfx_active[i] = 0;
        spiram_adpcm_sfx_volume[i] = 0;
        sfxLeft[i] = 0;
        audio_sfx_head[i] = audio_sfx_tail[i];
    }
}

void WolfMusic_stopSong(void)
{
    spiram_adpcm_music_active = 0;
    spiram_adpcm_music_volume = 0;
    musicLeft = 0;
}

void WolfMusic_stopAllPlayback(void)
{
    WolfMusic_stopSong();
    WolfAudio_stopSfx();
}

void WolfAudio_init(void)
{
    WolfMusic_stopAllPlayback();
    loadedSong = 255;
    sfxLoaded = 0;
    sound_enabled = 1;
}

bool WolfAudio_loadSfx(void)
{
    uint32_t length;
    if(WolfSpi_getBankCount() < WOLF_AUDIO_REQUIRED_BANKS)
    {
        WolfAudio_error = 1;
        ERROR(PSTR("ADPCM: SPI TOO SMALL"));
        return false;
    }
    bool ok = WolfPak_copyToSpi(WRES_AUDIO_SFX, WOLF_AUDIO_SFX_BASE >> 16, 0,
                                WOLF_AUDIO_SFX_BYTES, &length) && length == WOLF_AUDIO_SFX_BYTES;
    if(!ok) { WolfAudio_error = 2; return false; }
    /* Publish readiness only after all resident audio has loaded successfully. */
    if(!WolfMusic_loadSongToSpi(WOLF_AUDIO_VICTORY_SONG) || !WolfMusic_loadSongToSpi(WOLF_AUDIO_ENDLEVEL_SONG)) return false;
    sfxLoaded = 1;
    return true;
}

bool WolfMusic_loadSongToSpi(uint8_t song)
{
    uint32_t length;
    if(song >= sizeof(WolfAudio_songs) / sizeof(WolfAudio_songs[0])) return false;
    WolfMusic_stopAllPlayback();
    loadedSong = 255;
    musicBytes = pgm_read_dword(&WolfAudio_songs[song].bytes);
    musicLoop = pgm_read_dword(&WolfAudio_songs[song].loop);
    musicBank = WolfAudio_songBank(song);
    if(!(sfxLoaded && musicBank != 4) &&
       (!WolfPak_copyToSpi(WRES_MUSIC_BASE + song, musicBank, 0, musicBytes, &length) || length != musicBytes))
    {
        WolfAudio_error = 3;
        ERROR(PSTR("ADPCM MUSIC LOAD FAIL"));
        return false;
    }
    loadedSong = song;
    return true;
}

void WolfMusic_startSong(uint8_t song)
{
    if(loadedSong != song && !WolfMusic_loadSongToSpi(song)) return;
    WolfMusic_stopSong();
    audio_music_head = audio_music_tail;
    audio_music_reset_at = audio_music_head;
    audio_music_reset_pending = 1;
    audio_music_eof = 0;
    musicPos = (uint32_t)musicBank << 16;
    /* Intro and loop body are encoded independently. End the first producer
     * segment at the loop point so the existing boundary-reset protocol also
     * resets the decoder on its first arrival at the loop body. */
    musicLeft = (musicLoop && musicLoop != 0xffffffffUL) ? musicLoop : musicBytes;
    WolfAudio_service();
    spiram_adpcm_music_volume = 192;
    spiram_adpcm_music_active = 1;
}

void WolfAudio_playSfx(uint8_t slot, uint8_t volume, bool enemy)
{
    uint8_t i = enemy ? 1 : 0;
    if(!sfxLoaded || slot >= sizeof(WolfAudio_effects) / sizeof(WolfAudio_effects[0])) return;
    spiram_adpcm_sfx_active[i] = 0;
    spiram_adpcm_sfx_volume[i] = 0;
    audio_sfx_head[i] = audio_sfx_tail[i];
    audio_sfx_eof[i] = 0;
    sfxPos[i] = WOLF_AUDIO_SFX_BASE + pgm_read_dword(&WolfAudio_effects[slot].offset);
    sfxLeft[i] = pgm_read_word(&WolfAudio_effects[slot].bytes);
    WolfAudio_service();
    spiram_adpcm_sfx_pending_volume[i] = volume;
    spiram_adpcm_sfx_active[i] = 2; /* ISR resets at its next packed-byte boundary */
}

void WolfMusic_init(void) { WolfAudio_init(); }
void WolfMusic_serviceFrame(void) { WolfAudio_service(); WolfNetwork_pump(); }
void WolfMusic_waitVsync(uint8_t frames)
{
    while(frames--) { ClearVsyncFlag(); do { WolfAudio_service(); WolfNetwork_pump(); } while(!GetVsyncFlag()); }
    ClearVsyncFlag();
}
void WolfMusic_waitFramePaced(uint16_t started, uint8_t frames)
{
    /* Count every elapsed field, including work spanning multiple VSyncs.
     * Unsigned subtraction also handles the 16-bit counter wrapping. */
    while((uint16_t)((uint16_t)GetVsyncCounter() - started) < frames)
    {
        WolfAudio_service();
        WolfNetwork_pump();
    }
}
#else
volatile uint8_t audio_music_underruns, audio_sfx_underruns[2];
void WolfAudio_init(void) {}
bool WolfAudio_loadSfx(void) { return true; }
void WolfAudio_service(void) {}
void WolfAudio_playSfx(uint8_t id, uint8_t volume, bool enemy) { (void)id; (void)volume; (void)enemy; }
void WolfAudio_stopSfx(void) {}
void WolfMusic_init(void) {}
void WolfMusic_serviceFrame(void) {}
bool WolfMusic_loadSongToSpi(uint8_t song) { (void)song; return true; }
void WolfMusic_startSong(uint8_t song) { (void)song; }
void WolfMusic_stopSong(void) {}
void WolfMusic_stopAllPlayback(void) {}
void WolfMusic_waitVsync(uint8_t frames) { (void)frames; }
void WolfMusic_waitFramePaced(uint16_t started, uint8_t frames) { (void)started; (void)frames; }
#endif
