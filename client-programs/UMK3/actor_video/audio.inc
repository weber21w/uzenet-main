/* SFA2's ADPCM producer and unchanged three-lane scanline decoder. */
#include "audio_assets.h"
/* GPL-3.0-or-later. Raster-safe bus guard adapted from SFA2/bus.c. */
extern volatile u8 first_render_line,render_lines_count;
void AudioBusWait(u16 n){
    u8 margin=2+(n>>6);
    if(walk_ready&&render_lines_count)while(sync_phase&&sync_pulse>=252-first_render_line-render_lines_count&&sync_pulse<=252-first_render_line+margin);
}
static void AudioRead(u32 a,void *p,u16 n){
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
static void AudioHit(u8 id,u8 lane){
    /* A quick finishing strike must not cut off FINISH HIM/HER. */
    if(spiram_adpcm_sfx_active[0]&&audio_sfx_current[0]>=MK_NAME_SFX_BASE)lane=1;
    AudioCancel(lane);AudioEffectOn(lane,id);mk_sfx=id;
}
static void AudioEffect(u8 id){
    u8 lane=id>=MK_NAME_SFX_BASE?0:1;
    if(lane==0&&spiram_adpcm_sfx_active[0]&&audio_sfx_current[0]>=MK_NAME_SFX_BASE&&audio_sfx_current[0]<=MK_FLAWLESS_SFX){queued_name=id;return;}
    AudioCancel(lane);AudioEffectOn(lane,id);mk_sfx=id;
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
