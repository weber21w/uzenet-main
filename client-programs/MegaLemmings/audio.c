#include "audio.h"
#include "music_data.h"

static u8 audioMode=AUDIO_MODE_BOTH;
static u8 audioScene=0xffu;
static u8 audioVariant=0xffu;

#ifdef MEGALEMMINGS_HOST

static u16 hostSfxCount[AUDIO_SFX_COUNT];

void Audio_Init(void){
    u8 i;
    audioMode=AUDIO_MODE_BOTH;
    audioScene=0xffu;
    audioVariant=0xffu;
    for(i=0;i<AUDIO_SFX_COUNT;i++) hostSfxCount[i]=0;
}

void Audio_SetScene(u8 scene,u8 variant){
    audioScene=scene;
    audioVariant=variant;
}

void Audio_FrameStart(void){}
u8 Audio_PreloadPendingSong(void){ return 1u; }

void Audio_StopMusic(void){
    audioScene=0xffu;
    audioVariant=0xffu;
}

void Audio_Play(u8 sfx){
    if(audioMode!=AUDIO_MODE_OFF && sfx<AUDIO_SFX_COUNT) hostSfxCount[sfx]++;
}

void Audio_SetMode(u8 mode){
    audioMode=mode<AUDIO_MODE_COUNT?mode:AUDIO_MODE_BOTH;
}

void Audio_CycleMode(void){
    Audio_SetMode((u8)((audioMode+1u)%AUDIO_MODE_COUNT));
}

u8 Audio_Mode(void){ return audioMode; }

void Audio_HostResetStats(void){
    u8 i;
    for(i=0;i<AUDIO_SFX_COUNT;i++) hostSfxCount[i]=0;
}
u16 Audio_HostSfxCount(u8 sfx){ return sfx<AUDIO_SFX_COUNT?hostSfxCount[sfx]:0; }
u8 Audio_HostScene(void){ return audioScene; }
u8 Audio_HostVariant(void){ return audioVariant; }

#else

#include <avr/pgmspace.h>
#include <stdbool.h>
#include <uzebox.h>
#include "datafile.h"
#include "megalemmings_config.h"
#include <spiram.h>

/* The stock StopSong() intentionally fades notes. For transitions into SD-heavy
 * work we need a true cut so an infinite/held patch cannot ring through the
 * selector or loader. The kernel exposes tracks[] through kernel.h/uzebox.h. */

/* Music uses the kernel STREAM-RAM player with a 16-byte ring. Runtime song
 * bytes live in the appended MEGALEMM.DAT dependency; SFX/patch command streams
 * remain in flash. Audio_FrameStart() is the only SD refill point. */
#define MUSIC_MASTER_VOL 112u
#define PATCH_WAVE  0u
#define PATCH_NOISE 1u

/* Music instruments. TriggerCommon starts every envelope at 255, so these
 * patches only select a wave and set a gentle per-frame decay. */
static const char patchMusicLead[] PROGMEM={
    0,PC_WAVE,0,
    0,PC_ENV_SPEED,0,
    0,PATCH_END
};
static const char patchMusicPerc[] PROGMEM={
    0,PC_WAVE,2,
    0,PC_ENV_SPEED,0,
    0,PATCH_END
};
static const char patchMusicSaw[] PROGMEM={
    0,PC_WAVE,1,
    0,PC_ENV_SPEED,0,
    0,PATCH_END
};

/* Canonical MIDI channel-4 patch bank.  In data/midi/, channel 4 is the
 * noise voice and its note number selects one of patch slots 3..16.  The ten
 * Synth Drum pitch slots are intentionally kept distinct even where they
 * currently share a compact command stream, so they can be retuned later
 * without rewriting the canonical MIDI files. */
static const char patchMidiNoiseLow[] PROGMEM={
    0,PC_NOISE_PARAMS,0x1a, 0,PC_ENV_SPEED,-11,
    10,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchMidiNoiseMid[] PROGMEM={
    0,PC_NOISE_PARAMS,0x12, 0,PC_ENV_SPEED,-13,
    8,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchMidiNoiseHigh[] PROGMEM={
    0,PC_NOISE_PARAMS,0x09, 0,PC_ENV_SPEED,-16,
    6,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchMidiKick[] PROGMEM={
    0,PC_NOISE_PARAMS,0x1f, 0,PC_ENV_SPEED,-9,
    12,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchMidiSnare[] PROGMEM={
    0,PC_NOISE_PARAMS,0x0d, 0,PC_ENV_SPEED,-13,
    9,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchMidiHatClosed[] PROGMEM={
    0,PC_NOISE_PARAMS,0x03, 0,PC_ENV_SPEED,-24,
    4,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchMidiHatOpen[] PROGMEM={
    0,PC_NOISE_PARAMS,0x05, 0,PC_ENV_SPEED,-14,
    9,PC_NOTE_CUT,0, 0,PATCH_END
};

/* Short UI/action effects. Wave effects may temporarily steal music channels
 * 1/2, but the kernel deliberately never steals channel 0, keeping the lead
 * melody stable. Noise effects use channel 3. */
static const char patchUiMove[] PROGMEM={
    0,PC_WAVE,2, 0,PC_PITCH,68, 0,PC_ENV_SPEED,-18,
    5,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchUiConfirm[] PROGMEM={
    0,PC_WAVE,0, 0,PC_PITCH,72, 0,PC_ENV_SPEED,-12,
    2,PC_NOTE_UP,5, 6,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchUiBack[] PROGMEM={
    0,PC_WAVE,0, 0,PC_PITCH,67, 0,PC_ENV_SPEED,-12,
    2,PC_NOTE_DOWN,5, 6,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchSkillSelect[] PROGMEM={
    0,PC_WAVE,0, 0,PC_PITCH,76, 0,PC_ENV_SPEED,-16,
    5,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchSkillAssign[] PROGMEM={
    0,PC_WAVE,2, 0,PC_PITCH,61, 0,PC_ENV_SPEED,-10,
    2,PC_NOTE_UP,12, 7,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchSave[] PROGMEM={
    0,PC_WAVE,0, 0,PC_PITCH,64, 0,PC_ENV_SPEED,-7,
    2,PC_NOTE_UP,4, 2,PC_NOTE_UP,3, 8,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchExplosion[] PROGMEM={
    0,PC_NOISE_PARAMS,0x07, 0,PC_ENV_SPEED,-10,
    18,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchDrown[] PROGMEM={
    0,PC_NOISE_PARAMS,0x19, 0,PC_ENV_SPEED,-15,
    12,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchBurn[] PROGMEM={
    0,PC_NOISE_PARAMS,0x03, 0,PC_ENV_SPEED,-13,
    15,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchWin[] PROGMEM={
    0,PC_WAVE,0, 0,PC_PITCH,60, 0,PC_ENV_SPEED,-5,
    3,PC_NOTE_UP,4, 3,PC_NOTE_UP,3, 3,PC_NOTE_UP,5,
    14,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchFail[] PROGMEM={
    0,PC_WAVE,1, 0,PC_PITCH,60, 0,PC_ENV_SPEED,-6,
    4,PC_NOTE_DOWN,3, 4,PC_NOTE_DOWN,4, 4,PC_NOTE_DOWN,5,
    12,PC_NOTE_CUT,0, 0,PATCH_END
};
static const char patchPause[] PROGMEM={
    0,PC_WAVE,2, 0,PC_PITCH,72, 0,PC_ENV_SPEED,-14,
    3,PC_NOTE_DOWN,7, 6,PC_NOTE_CUT,0, 0,PATCH_END
};

enum {
    /* Canonical tonal MIDI program numbers. */
    PATCH_MUSIC_SQUARE=0,
    PATCH_MUSIC_SAW=1,
    PATCH_MUSIC_PERC=2,

    /* Canonical channel-4 note-as-patch numbers. */
    PATCH_MIDI_SYN53=3,
    PATCH_MIDI_SYN55=4,
    PATCH_MIDI_SYN56=5,
    PATCH_MIDI_SYN57=6,
    PATCH_MIDI_SYN58=7,
    PATCH_MIDI_SYN60=8,
    PATCH_MIDI_SYN61=9,
    PATCH_MIDI_SYN62=10,
    PATCH_MIDI_SYN64=11,
    PATCH_MIDI_SYN65=12,
    PATCH_MIDI_KICK=13,
    PATCH_MIDI_SNARE=14,
    PATCH_MIDI_HAT_CLOSED=15,
    PATCH_MIDI_HAT_OPEN=16,

    /* Game/UI SFX follow the stable MIDI bank. */
    PATCH_UI_MOVE=17,
    PATCH_UI_CONFIRM,
    PATCH_UI_BACK,
    PATCH_SKILL_SELECT,
    PATCH_SKILL_ASSIGN,
    PATCH_SAVE,
    PATCH_EXPLOSION,
    PATCH_DROWN,
    PATCH_BURN,
    PATCH_WIN,
    PATCH_FAIL,
    PATCH_PAUSE
};

static const struct PatchStruct audioPatches[] PROGMEM={
    {PATCH_WAVE,0,patchMusicLead,0,0},       /* 0 square */
    {PATCH_WAVE,0,patchMusicSaw,0,0},        /* 1 saw/bass */
    {PATCH_WAVE,0,patchMusicPerc,0,0},       /* 2 percussive tone */

    {PATCH_NOISE,0,patchMidiNoiseLow,0,0},   /* 3  source Synth Drum 53 */
    {PATCH_NOISE,0,patchMidiNoiseLow,0,0},   /* 4  source Synth Drum 55 */
    {PATCH_NOISE,0,patchMidiNoiseLow,0,0},   /* 5  source Synth Drum 56 */
    {PATCH_NOISE,0,patchMidiNoiseMid,0,0},   /* 6  source Synth Drum 57 */
    {PATCH_NOISE,0,patchMidiNoiseMid,0,0},   /* 7  source Synth Drum 58 */
    {PATCH_NOISE,0,patchMidiNoiseMid,0,0},   /* 8  source Synth Drum 60 */
    {PATCH_NOISE,0,patchMidiNoiseHigh,0,0},  /* 9  source Synth Drum 61 */
    {PATCH_NOISE,0,patchMidiNoiseHigh,0,0},  /* 10 source Synth Drum 62 */
    {PATCH_NOISE,0,patchMidiNoiseHigh,0,0},  /* 11 source Synth Drum 64 */
    {PATCH_NOISE,0,patchMidiNoiseHigh,0,0},  /* 12 source Synth Drum 65 */
    {PATCH_NOISE,0,patchMidiKick,0,0},       /* 13 GM bass drum */
    {PATCH_NOISE,0,patchMidiSnare,0,0},      /* 14 GM snare */
    {PATCH_NOISE,0,patchMidiHatClosed,0,0},  /* 15 GM closed/pedal hat */
    {PATCH_NOISE,0,patchMidiHatOpen,0,0},    /* 16 GM open hat */

    {PATCH_WAVE,0,patchUiMove,0,0},
    {PATCH_WAVE,0,patchUiConfirm,0,0},
    {PATCH_WAVE,0,patchUiBack,0,0},
    {PATCH_WAVE,0,patchSkillSelect,0,0},
    {PATCH_WAVE,0,patchSkillAssign,0,0},
    {PATCH_WAVE,0,patchSave,0,0},
    {PATCH_NOISE,0,patchExplosion,0,0},
    {PATCH_NOISE,0,patchDrown,0,0},
    {PATCH_NOISE,0,patchBurn,0,0},
    {PATCH_WAVE,0,patchWin,0,0},
    {PATCH_WAVE,0,patchFail,0,0},
    {PATCH_WAVE,0,patchPause,0,0}
};

/* Cleaned MIDI files are converted by tools/build_music_pack.py into the
 * UZMU tail of MEGALEMM.DAT. The producer loops by wrapping its source offset;
 * the kernel receives a logically endless STREAM byte sequence. */

static const u8 sfxPatch[AUDIO_SFX_COUNT] PROGMEM={
    PATCH_UI_MOVE,PATCH_UI_CONFIRM,PATCH_UI_BACK,PATCH_SKILL_SELECT,
    PATCH_SKILL_ASSIGN,PATCH_SAVE,PATCH_EXPLOSION,PATCH_DROWN,
    PATCH_BURN,PATCH_WIN,PATCH_FAIL,PATCH_PAUSE
};
static const u8 sfxVolume[AUDIO_SFX_COUNT] PROGMEM={
    120,150,138,118,160,155,190,150,170,180,170,120
};

static const u8 levelMusicIds[MEGALEMMINGS_LEVEL_MUSIC_COUNT] PROGMEM={
    MEGALEMMINGS_MUSIC_LEVEL1,MEGALEMMINGS_MUSIC_LEVEL2,MEGALEMMINGS_MUSIC_LEVEL3,MEGALEMMINGS_MUSIC_LEVEL4,
    MEGALEMMINGS_MUSIC_LEVEL5,MEGALEMMINGS_MUSIC_LEVEL6,MEGALEMMINGS_MUSIC_LEVEL7,MEGALEMMINGS_MUSIC_LEVEL9,
    MEGALEMMINGS_MUSIC_LEVEL10,MEGALEMMINGS_MUSIC_LEVEL11,MEGALEMMINGS_MUSIC_LEVEL12,MEGALEMMINGS_MUSIC_LEVEL13,
    MEGALEMMINGS_MUSIC_LEVEL14,MEGALEMMINGS_MUSIC_LEVEL15,MEGALEMMINGS_MUSIC_LEVEL16,MEGALEMMINGS_MUSIC_LEVEL17
};

#define MUSIC_ID_NONE 0xffu
#define UZMU_HEADER_SIZE 16u
#define UZMU_ENTRY_SIZE 12u
#define UZMU_FLAG_LOOP 1u
#define UZMU_FLAG_SPI_CACHE 0x80u
#define MUSIC_REFILL_LOW_WATER 11u

static u8 currentSong=MUSIC_ID_NONE;
static u8 pendingSong=MUSIC_ID_NONE;
static u8 pendingDirty;
static u8 musicPackChecked;
static u8 streamFlags;
static u16 streamLength;
static u16 streamLoop;
static u16 streamSourcePos;
static u32 streamOffset;

static u16 rd16a(const u8 *p){ return (u16)p[0]|((u16)p[1]<<8); }
static u32 rd32a(const u8 *p){ return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }

static u8 sceneSongId(u8 scene,u8 variant){
    if(scene==AUDIO_SCENE_MENU) return MEGALEMMINGS_MUSIC_TITLE;
    if(scene==AUDIO_SCENE_GAME)
        return pgm_read_byte(&levelMusicIds[variant%MEGALEMMINGS_LEVEL_MUSIC_COUNT]);
    if(scene==AUDIO_SCENE_RESULT)
        return variant?MEGALEMMINGS_MUSIC_FAILURE:MEGALEMMINGS_MUSIC_SUCCESS;
    return MUSIC_ID_NONE;
}

static void emptySongBuffer(void){
    while(SongBufBytes()) (void)SongBufRead();
}

static void stopStream(void){
    StopSong();
    emptySongBuffer();
    currentSong=MUSIC_ID_NONE;
    streamLength=streamLoop=streamSourcePos=0;
    streamOffset=0;
    streamFlags=0;
}

static void hardCutMusicVoices(void){
    u8 i;
    /* Preserve priority SFX, but make ordinary music voices silent immediately.
     * Clearing PLAYING guarantees ProcessMusic writes mixer volume 0 on the
     * next sound-engine update instead of following StopSong's -6 fade. */
    for(i=0;i<CHANNELS;i++) if(!(tracks[i].flags&TRACK_FLAGS_PRIORITY)){
        tracks[i].noteVol=0;
        tracks[i].envelopeVol=0;
        tracks[i].envelopeStep=0;
        tracks[i].flags&=(u8)~TRACK_FLAGS_PLAYING;
        tracks[i].patchCommandStreamPos=0;
        SetMixerVolume(tracks[i].channel,0);
    }
}

static u8 checkMusicPack(void){
    u8 *h=DataFile_Scratch();
    u16 got=0;
    if(musicPackChecked) return musicPackChecked==1u;
    musicPackChecked=2u;
    if(!DataFile_Ready() || !DataFile_Seek(MEGALEMMINGS_MUSIC_PACK_OFFSET) ||
       !DataFile_Read(h,UZMU_HEADER_SIZE,&got) || got!=UZMU_HEADER_SIZE) return 0;
    if(h[0]!='U' || h[1]!='Z' || h[2]!='M' || h[3]!='U' || h[4]!=1u ||
       h[5]!=UZMU_HEADER_SIZE || h[6]!=UZMU_ENTRY_SIZE || h[7]!=MEGALEMMINGS_MUSIC_COUNT ||
       rd32a(&h[8])!=UZMU_HEADER_SIZE) return 0;
    musicPackChecked=1u;
    return 1;
}

static u8 loadSongEntry(u8 id){
    u8 *e=DataFile_Scratch();
    u16 got=0;
    u32 pos;
    if(id>=MEGALEMMINGS_MUSIC_COUNT || !checkMusicPack()) return 0;
    pos=MEGALEMMINGS_MUSIC_PACK_OFFSET+UZMU_HEADER_SIZE+(u32)id*UZMU_ENTRY_SIZE;
    if(!DataFile_Seek(pos) || !DataFile_Read(e,UZMU_ENTRY_SIZE,&got) || got!=UZMU_ENTRY_SIZE) return 0;
    streamOffset=rd32a(e);
    streamLength=rd16a(e+4);
    streamLoop=rd16a(e+6);
    streamFlags=e[8];
    if(e[9]!=id || !streamLength || streamLoop>=streamLength || (streamFlags&~UZMU_FLAG_LOOP)) return 0;
    streamSourcePos=0;
    return 1;
}

/* Fill all currently free bytes in the 16-byte kernel ring. A circular ring
 * intentionally has one sentinel slot, so at most 15 bytes are resident. */
static void refillSongBuffer(void){
    u8 *temp=DataFile_Scratch();
    u8 freeBytes;
    if(currentSong==MUSIC_ID_NONE || !streamLength) return;
    /* Every generated simultaneous command burst is <=11 bytes. Keeping at
     * least that much resident avoids stalls while batching tiny SD reads. */
    if(SongBufBytes()>=MUSIC_REFILL_LOW_WATER) return;
    freeBytes=(u8)(15u-SongBufBytes());
    while(freeBytes){
        u16 left;
        u16 want,got=0;
        u8 i;
        if(streamSourcePos>=streamLength){
            if(!(streamFlags&UZMU_FLAG_LOOP)) break;
            streamSourcePos=streamLoop;
        }
        left=(u16)(streamLength-streamSourcePos);
        want=left<freeBytes?left:freeBytes;
        if(!want) break;
        if(streamFlags&UZMU_FLAG_SPI_CACHE){
            SpiRamReadInto(UL_MUSIC_CACHE_BANK,
                           (u16)(UL_MUSIC_CACHE_ADDR+streamSourcePos),temp,want);
            got=want;
        }else{
            if(DataFile_Position()!=streamOffset+(u32)streamSourcePos &&
               !DataFile_Seek(streamOffset+(u32)streamSourcePos)) break;
            if(!DataFile_Read(temp,want,&got) || !got) break;
        }
        for(i=0;i<(u8)got && !SongBufFull();i++) SongBufWrite(temp[i]);
        streamSourcePos=(u16)(streamSourcePos+got);
        freeBytes=(u8)(15u-SongBufBytes());
    }
}

static void startPendingSong(void){
    u8 id=pendingSong;
    u8 cached=(u8)(id!=MUSIC_ID_NONE && currentSong==id &&
                   (streamFlags&UZMU_FLAG_SPI_CACHE));
    if(cached){
        /* The level-load reservation already copied this complete song to SPI.
         * Reset only the consumer; preserve cached stream metadata. */
        StopSong();
        emptySongBuffer();
        streamSourcePos=0;
    }else{
        stopStream();
    }
    pendingDirty=0;
    if(audioMode!=AUDIO_MODE_BOTH || id==MUSIC_ID_NONE) return;
    if(!cached && !loadSongEntry(id)) return;
    currentSong=id;
    refillSongBuffer();
    if(SongBufBytes()>=2u) StartSong();
    else stopStream();
}

u8 __attribute__((noinline)) Audio_PreloadPendingSong(void){
    u8 *temp=DataFile_Scratch();
    u16 done=0;
    u8 id=pendingSong;

    if(audioMode!=AUDIO_MODE_BOTH || id==MUSIC_ID_NONE) return 1u;
    /* Level loading always enters here with music stopped and SD/SPI reserved.
     * Keep pendingSong/pendingDirty intact so Audio_FrameStart() starts the
     * cached song normally on the next field. */
    stopStream();
    if(!loadSongEntry(id) || streamLength>UL_MUSIC_CACHE_BYTES) return 0u;
    if(!DataFile_Seek(streamOffset)) return 0u;
    while(done<streamLength){
        u16 left=(u16)(streamLength-done);
        u16 want=left>DATAFILE_SCRATCH_BYTES?DATAFILE_SCRATCH_BYTES:left;
        u16 got=0;
        if(!DataFile_Read(temp,want,&got) || got!=want) return 0u;
        SpiRamWriteFrom(UL_MUSIC_CACHE_BANK,(u16)(UL_MUSIC_CACHE_ADDR+done),temp,want);
        done=(u16)(done+want);
    }
    currentSong=id;
    streamSourcePos=0;
    streamFlags|=UZMU_FLAG_SPI_CACHE;
    return 1u;
}

void Audio_Init(void){
    audioMode=AUDIO_MODE_BOTH;
    audioScene=0xffu;
    audioVariant=0xffu;
    currentSong=pendingSong=MUSIC_ID_NONE;
    pendingDirty=0;
    musicPackChecked=0;
    streamFlags=0; streamLength=streamLoop=streamSourcePos=0; streamOffset=0;
    InitMusicPlayer(audioPatches);
    SetMasterVolume(MUSIC_MASTER_VOL);
}

void Audio_StopMusic(void){
    s8 fxEnvelopeStep[CHANNELS];
    u8 fxMask=0,i;
    pendingSong=MUSIC_ID_NONE;
    pendingDirty=0;
    audioScene=0xffu;
    audioVariant=0xffu;
    /* StopSong() changes envelopeStep on every channel, including priority SFX.
     * Preserve those few SFX bytes around the call so big-load music shutdown
     * never truncates a menu confirm/back effect. */
    for(i=0;i<CHANNELS;i++) if(tracks[i].flags&TRACK_FLAGS_PRIORITY){
        fxMask|=(u8)(1u<<i);
        fxEnvelopeStep[i]=tracks[i].envelopeStep;
    }
    stopStream();
    for(i=0;i<CHANNELS;i++) if(fxMask&(u8)(1u<<i))
        tracks[i].envelopeStep=fxEnvelopeStep[i];
    hardCutMusicVoices();
}

void Audio_SetScene(u8 scene,u8 variant){
    u8 song;
    if(scene==audioScene && variant==audioVariant) return;
    audioScene=scene;
    audioVariant=variant;
    song=sceneSongId(scene,variant);
    if(song!=pendingSong || song!=currentSong){ pendingSong=song; pendingDirty=1; }
}

/* Called once per game frame, immediately after waitDisplayBufferAvailable().
 * It must remain the only normal-play SD music I/O site. */
void __attribute__((noinline)) Audio_FrameStart(void){
    if(pendingDirty){ startPendingSong(); return; }
    if(audioMode==AUDIO_MODE_BOTH) refillSongBuffer();
}

void Audio_Play(u8 sfx){
    if(audioMode==AUDIO_MODE_OFF || sfx>=AUDIO_SFX_COUNT) return;
    TriggerFx(pgm_read_byte(&sfxPatch[sfx]),pgm_read_byte(&sfxVolume[sfx]),true);
}

void Audio_SetMode(u8 mode){
    audioMode=mode<AUDIO_MODE_COUNT?mode:AUDIO_MODE_BOTH;
    if(audioMode==AUDIO_MODE_OFF){
        SetMasterVolume(0);
        pendingSong=MUSIC_ID_NONE; pendingDirty=1;
    }else{
        SetMasterVolume(MUSIC_MASTER_VOL);
        if(audioMode==AUDIO_MODE_BOTH) pendingSong=sceneSongId(audioScene,audioVariant);
        else pendingSong=MUSIC_ID_NONE;
        pendingDirty=1;
    }
}

void Audio_CycleMode(void){
    Audio_SetMode((u8)((audioMode+1u)%AUDIO_MODE_COUNT));
}

u8 Audio_Mode(void){ return audioMode; }

#endif
