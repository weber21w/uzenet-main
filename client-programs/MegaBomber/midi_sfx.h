#ifndef MEGABOMBER_MIDI_SFX_H
#define MEGABOMBER_MIDI_SFX_H
#include "adpcm_sfx_ids.h"
#include "adpcm_voice_ids.h"

/* Shared sound-event IDs also have MIDI patches. All mappings live in flash;
   type-2 tonal effects preempt supporting music on voice 4; noise effects
   share voice 3 with percussion. Channel 5's wave is patch metadata. */
static void MbMidiSfx(u8 id,bool retrig){
    static const u8 fx[MB_SFX_COUNT] PROGMEM={
        6,5,3,23,24,9,10,8,16,13,15,4,17,19,20,21,25
    };
    if(id<MB_SFX_COUNT){
        /* Kick and landing share the approved short noise/tonal combination. */
        if(id==MB_SFX_KICK) TriggerFx(9,255,retrig);
        TriggerFx(pgm_read_byte(&fx[id]),255,retrig);
        /* The original pause cue uses two independently rising tones. The
           pause menu has stopped music, leaving both supporting voices free. */
        if(id==MB_SFX_PAUSE) TriggerFx(39,255,retrig);
    }
}
static void MbMidiVoice(u8 id,bool retrig){
    /* Synth cues retain each event's identity; this bank does not store PCM
       speech. Death and throw also use these patches through direct FX calls. */
    static const u8 voice[MB_VOICE_COUNT] PROGMEM={40,7,41,11,26};
    if(id<MB_VOICE_COUNT) TriggerFx(pgm_read_byte(&voice[id]),255,retrig);
}
#endif
