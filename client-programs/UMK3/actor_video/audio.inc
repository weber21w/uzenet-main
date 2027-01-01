/* SFA2's ADPCM producer and unchanged three-lane scanline decoder. */
#include "audio_assets.h"
/* GPL-3.0-or-later. Raster-safe bus guard adapted from SFA2/bus.c. */
extern volatile u8 first_render_line,render_lines_count;
void AudioBusWait(u16 n){
    u8 margin=2+(n>>6);
    if(walk_ready&&render_lines_count)while(sync_phase&&sync_pulse>=252-first_render_line-render_lines_count&&sync_pulse<=252-first_render_line+margin);
}
static void AudioRead(SpiAddress a,void *p,u16 n){
    Read(a,p,n);
}
#include "audio_stream.h"
volatile u8 mk_music=255,mk_sfx=255,mk_audio_loaded,mk_audio_underflows,mk_loaded_music=255;
static u8 queued_name=255;
static void AudioClearUnderflows(void){
    mk_audio_underflows=audio_music_underruns=0;
    audio_sfx_underruns[0]=audio_sfx_underruns[1]=0;
}
static void AudioStop(void){AudioStreamsStop();mk_music=mk_sfx=queued_name=255;}
static u8 AudioAnnouncer(u8 id){
    return (id>=MK_NAME_SFX_BASE&&id<=MK_FLAWLESS_SFX)||id==MK_FIGHT_SFX||(id>=MK_SMOKE_SFX&&id<=MK_SMOKE_SFX+1);
}
static void AudioHit(u8 id,u8 lane){
    /* A quick finishing strike must not cut off FINISH HIM/HER. */
    if(spiram_adpcm_sfx_active[0]&&AudioAnnouncer(audio_sfx_current[0]))lane=1;
    /* Keep the native bicycle voice through paired smacks on either lane.
       Announcer requests retain priority. With both lanes protected, an
       ordinary impact yields rather than replacing speech. */
    if(spiram_adpcm_sfx_active[lane]&&audio_sfx_current[lane]==MK_SONYA_BIKE_VOICE_SFX&&
       id!=MK_SONYA_BIKE_VOICE_SFX&&!AudioAnnouncer(id)){
        lane^=1;
        if(spiram_adpcm_sfx_active[lane]&&(AudioAnnouncer(audio_sfx_current[lane])||audio_sfx_current[lane]==MK_SONYA_BIKE_VOICE_SFX))return;
    }
    AudioCancel(lane);AudioEffectOn(lane,id);mk_sfx=id;
}
/* Animation footsteps use a free lane without replacing a voice or impact. */
static void AudioFootstep(u8 id){
    if(!spiram_adpcm_sfx_active[1])AudioHit(id,1);
    else if(!spiram_adpcm_sfx_active[0])AudioHit(id,0);
}
static void AudioEffect(u8 id){
    u8 lane=AudioAnnouncer(id)?0:1;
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
    /* Quick voices yield to existing impacts/announcers and use a free lane. */
    if(audio_sfx_request!=255){u8 id=audio_sfx_request;audio_sfx_request=255;if(id>=MK_QUICK_VOICE_BASE)AudioFootstep(id);else AudioEffect(id);}
    if(!spiram_adpcm_sfx_active[0]&&queued_name!=255){u8 id=queued_name;queued_name=255;AudioEffect(id);}
    mk_sfx=spiram_adpcm_sfx_active[0]?audio_sfx_current[0]:spiram_adpcm_sfx_active[1]?audio_sfx_current[1]:255;
    mk_audio_underflows|=audio_music_underruns|audio_sfx_underruns[0]|audio_sfx_underruns[1];
}

/* Same one-field flag semantics as WaitVsync(1), while continuing to feed
 * the HSync decoder. Short SFX rings cannot cover an entire idle field. */
static void AudioWaitField(void){
    while(!GetVsyncFlag())AudioService();
    ClearVsyncFlag();AudioService();
}
