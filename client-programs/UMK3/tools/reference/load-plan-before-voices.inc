/* Historical four-region loader getter, before adding voice-tail regions.
 * Kept only for the exhaustive cache/prefetch migration comparison. */
static __attribute__((noinline)) void LoadPlanGet(u8 frontend,u8 bank,LoadPlan *p){
    u32 skip=0;
    p->source=MK_ASSET_BYTES+MK_FRONT_BYTES;
    if(!bank){
        p->source=frontend==1?MK_ASSET_BYTES:0;p->address=0;
        p->bytes=frontend==2?0:frontend==1?MK_FRONT_BYTES:graphics_loaded?MK_FRONT_BYTES:MK_ASSET_BYTES;
        if(frontend==1)skip=boot_loaded<p->bytes?boot_loaded:p->bytes;
    }else if(bank==1){
        p->address=MK_AUDIO_BASE;p->bytes=mk_audio_loaded?0:MK_AUDIO_RESIDENT_BYTES;
        if(!mk_audio_loaded&&frontend==1&&boot_loaded>MK_FRONT_BYTES)skip=boot_loaded-MK_FRONT_BYTES;
    }else if(bank==2){
        u8 music=mk_stage%3;
        p->address=MK_MUSIC_SLOT;
        p->source+=MK_AUDIO_RESIDENT_BYTES+(u32)music*MK_FIGHT_MUSIC_BYTES;
        p->bytes=frontend==1||mk_loaded_music==music?0:MK_FIGHT_MUSIC_BYTES;
    }else{
        u8 arena=mk_stage;
        p->address=MK_WORLD_SLOT;
        u32 start=pgm_read_dword(&mk_world_offsets[arena]);
        p->source+=MK_AUDIO_BYTES+start;
        p->bytes=frontend==1||mk_world_loaded==arena?0:pgm_read_dword(&mk_world_offsets[arena+1])-start;
    }
    p->source+=skip;p->address+=skip;p->bytes-=skip;
}
