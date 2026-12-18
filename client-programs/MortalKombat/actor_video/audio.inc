/* SFA2's ADPCM producer and unchanged three-lane scanline decoder. */
#include "audio_assets.h"
/* GPL-3.0-or-later. Raster-safe bus guard adapted from SFA2/bus.c. */
/* Fill existing mixer-LUT alignment space without changing the bus guard. */
void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) AudioBusWait(u16 n){
    u8 margin=2+(n>>6);
    if(walk_ready)while(sync_phase&&sync_pulse>=252-FIRST_RENDER_LINE-WALK_HEIGHT&&sync_pulse<=252-FIRST_RENDER_LINE+margin);
}
static void AudioRead(u32 a,void *p,u16 n){
    AudioBusWait(n);
    u8 busy=walk_busy;walk_busy=1;Read(a,p,n);walk_busy=busy;
}
#include "audio_stream.h"
volatile u8 mk_music=255,mk_sfx=255,mk_audio_loaded,mk_audio_underflows,mk_loaded_music=255;
static u8 queued_name=255;
static void AudioClearUnderflows(void){
    mk_audio_underflows=audio_music_underruns=0;
    audio_sfx_underruns[0]=audio_sfx_underruns[1]=0;
}
static void __attribute__((noinline)) AudioStop(void){AudioStreamsStop();mk_music=mk_sfx=queued_name=255;}
/* Casting effects share the bank with names but are not announcer speech. */
static u8 __attribute__((noinline)) AudioAnnouncer(u8 id){return (u8)(id-MK_NAME_SFX_BASE)<MK_SPECIAL_SFX_BASE-MK_NAME_SFX_BASE||id==MK_FATALITY_SFX;}
static void AudioHit(u8 id,u8 lane){
#if MK_NET
    if(mk_net_active&&mk_net_simulating){mk_net_sound[lane]=id|128;return;}
#endif
    /* The Genesis has one sample voice and the newest sound takes it
       (native-audio-priority-reference: each start is preceded by a stop).
       A quick finishing strike must not cut off FINISH HIM/HER. */
    if(spiram_adpcm_sfx_active[0]&&AudioAnnouncer(audio_sfx_current[0]))lane=1;
    else AudioCancel(lane^1);
    AudioCancel(lane);AudioEffectOn(lane,id);mk_sfx=id;
}
static void AudioEffect(u8 id){
    u8 lane=AudioAnnouncer(id)?0:1;
#if MK_NET
    if(mk_net_active&&mk_net_simulating){mk_net_sound[lane]=id;return;}
#endif
    if(lane==0&&spiram_adpcm_sfx_active[0]&&AudioAnnouncer(audio_sfx_current[0])){queued_name=id;return;}
    AudioHit(id,lane);
}
static void AudioMusic(u8 id){
    if(mk_music==id)return;
    AudioStop();AudioSelectTrack(id);AudioStart();mk_music=id;
}
static void AudioService(void){
    if(!mk_audio_loaded)return;
    AudioRefill();MbAdpcmVsyncService();
    /* Keep SFA2's diagnostic/event request interface. */
    if(audio_sfx_request!=255){u8 id=audio_sfx_request;audio_sfx_request=255;AudioEffect(id);}
    if(!spiram_adpcm_sfx_active[0]&&queued_name!=255){u8 id=queued_name;queued_name=255;AudioEffect(id);}
    mk_sfx=spiram_adpcm_sfx_active[0]?audio_sfx_current[0]:spiram_adpcm_sfx_active[1]?audio_sfx_current[1]:255;
    mk_audio_underflows|=audio_music_underruns|audio_sfx_underruns[0]|audio_sfx_underruns[1];
}

/* Shared menu/transition field wait keeps repeated call sites out of flash. */
static void __attribute__((noinline)) WaitAudioField(void){WaitVsync(1);AudioService();}
