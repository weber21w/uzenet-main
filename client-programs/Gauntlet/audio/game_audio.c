/* Offline NES sound-driver output, decoded once per game frame. No divides
 * or ROM emulation in the raster/update path. SFX temporarily borrow their
 * original channel, while the background music keeps advancing. */
#include "game_audio.h"
#include "2a03.h"
#include "nes_audio.h"
#include "speech.h"
#include <avr/interrupt.h>
#include <string.h>
#include "../spi-small.h"
#include "default/level.h"
#include "frontend_data.h"
#include "../monsters.h"
extern GAME_STATE u8 gauntlet_frontend;
static u16 music;
static const u8 *effect;
static u8 music_wait,effect_wait,effect_mask;
static u8 music_state[16],effect_state[16];
volatile u8 game_sfx;
volatile u16 game_music_frames;
u8 game_music_track;
extern void GameAudioApply(const u8 *music,const u8 *effect,u8 mask);
extern u8 GameMusicDecode(const u8 *block,u8 *state,u8 frontend);

void GameAudioStart(void){
    music=gauntlet_frontend?0:2;music_wait=0;effect=0;effect_wait=0;
    game_sfx=0;game_music_frames=0;memset(music_state,0,16);
}
#if GAUNTLET_TAS_COMPAT
void GameHurtVoice(u16 health){
    /* NES $8f7f: health modulo eight, class table $8f9c (32/33/31/31). */
    if(!(health&7))SpeechStart(2);
}
#endif
#if !GAUNTLET_TAS_COMPAT
/* High ID bits encode the existing pulse/noise channel mask. */
static const struct {u8 id;const u8 *stream;} game_cues[] PROGMEM __attribute__((used))={
    {0x26,(const u8 *)(FRONT_CONFIRM-65536UL)},
    {0x12,nes_sound_12},{0x13|192,nes_sound_13},{0x28|64,nes_sound_28},
    {SFX_TELEPORT,nes_sound_23},{SFX_EQUIPMENT,nes_sound_11},
    {SFX_STUN|64,nes_sound_24},{SFX_LETTER,nes_sound_25},
    {SFX_EXIT|128,nes_sound_22},{SFX_LEVELUP,nes_sound_10},
    {SFX_SHOT,nes_sound_18},{SFX_TREASURE,nes_sound_16},{SFX_KEY,nes_sound_1a},
    {SFX_HIT|64,nes_sound_1b},{SFX_SHOT_HIT|64,nes_sound_17},
    {SFX_DOOR|64,nes_sound_1c},{SFX_POTION,nes_sound_0f},{SFX_BOMB|64,nes_sound_15},
};
_Static_assert(sizeof(game_cues)==54,"Assembly sound cue table layout");
asm(".global game_cues");
#else
void GameSound(u8 id){
    if(id==SFX_FOOD||id==SFX_DEATH){SpeechStart(id==SFX_DEATH);return;}
    if(id==SFX_EXIT)SpeechEnabled=0;
    /* Repeated firing cannot cut off a pickup or impact cue. */
    if(id==SFX_SHOT&&effect&&game_sfx!=SFX_SHOT)return;
    static const struct {u8 id;const u8 *stream;u8 mask;} cues[] PROGMEM={
        {0x12,nes_sound_12,1},{0x13,nes_sound_13,7},{0x28,nes_sound_28,8},
        {SFX_TELEPORT,nes_sound_23,1},
        {SFX_EQUIPMENT,nes_sound_11,1},
        {SFX_STUN,nes_sound_24,8},
        {SFX_LETTER,nes_sound_25,1},
        {SFX_EXIT,nes_sound_22,9},
        {SFX_LEVELUP,nes_sound_10,1},
        {SFX_SHOT,nes_sound_18,1},
        {SFX_TREASURE,nes_sound_16,1},
        {SFX_KEY,nes_sound_1a,1},
        {SFX_HIT,nes_sound_1b,8},
        {SFX_SHOT_HIT,nes_sound_17,8},
        {SFX_DOOR,nes_sound_1c,8},
        {SFX_POTION,nes_sound_0f,1},
        {SFX_BOMB,nes_sound_15,8},
    };
    u8 i=0;
    while(pgm_read_byte(&cues[i].id)!=id){if(++i==sizeof(cues)/sizeof(cues[0]))return;}
    effect=(const u8 *)pgm_read_word(&cues[i].stream);
    effect_mask=pgm_read_byte(&cues[i].mask);
    effect_wait=0;game_sfx=id;memset(effect_state,0,16);
}
#endif
extern u8 EffectByte(const u8 *p);
asm(".global effect, effect_wait, effect_mask, effect_state");
extern void GameEffectDecode(void);
#if !GAUNTLET_TAS_COMPAT
_Static_assert(LEVEL_PACK_SIZE==108225UL&&FRONT_AUDIO==123000UL&&FRONT_TITLE_SIZE==7156UL,"Assembly audio stream bases");
asm(".global music, music_wait, music_state");
/* The reference orchestration remains in TAS builds. Channel decoding,
 * effect priority and mixer commit rules are shared by both paths. */
#else
void GameAudioTick(u8 paused){
    /* Keep the saved-register range contiguous so -mcall-prologues can use
     * the shared entry/exit instead of emitting a private frame sequence. */
    asm volatile("" ::: "r16","r17");
    if(SpeechEnabled)SpeechPause(paused);
    if(paused){ApuPulse1Amp=0;ApuPulse2Amp=0;ApuTriAmp=0;ApuNoiseAmp=0;return;}
    extern u8 dragon_scene;
    if(!dragon_scene){
    ++game_music_frames;
    if(!music_wait){
        u8 block[19];u32 base=gauntlet_frontend?(gauntlet_frontend==1?FRONT_AUDIO:FRONT_AUDIO+FRONT_TITLE_SIZE):LEVEL_PACK_SIZE;u32 address=base+music;
        SpiRamReadInto(address>>16,(u16)address,block,19);
        /* Scores carry a zero-duration terminator, including menu tracks. */
        if(!block[0]){
            music=0;
            if(!gauntlet_frontend)SpiRamReadInto(base>>16,(u16)base,&music,2);
            address=base+music;
            SpiRamReadInto(address>>16,(u16)address,block,19);
        }
        music_wait=block[0];
        music+=GameMusicDecode(block,music_state,gauntlet_frontend);
    }
    --music_wait;
    }
    if(effect){
        if(!effect_wait){
            if(!EffectByte(effect)){effect=0;game_sfx=0;}
            else GameEffectDecode();
        }
        if(effect)--effect_wait;
    }
    GameAudioApply(music_state,effect_state,effect?effect_mask:0);
}
#endif
