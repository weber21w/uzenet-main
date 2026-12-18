/* Native stage planes share one reusable SPI slot; fighters stay resident. */
#if MK_SFA_BACKGROUND
#include "scroll_fast_runs.h"
#else
#include "scroll_runs.h"
#endif
/* Match each row's retained viewport to its opaque/foreground plane. */
static u8 SceneRate(u8 y){
    static u8 previous_line=255,end,run,rate;
    if(y<previous_line){run=pgm_read_byte(&mk_world_run_offsets[mk_stage]);end=0;}
    previous_line=y;
    while(y>=end){
        end=pgm_read_byte(&mk_world_runs[run].end);
        u16 info=pgm_read_word(&mk_world_runs[run++].info);
        rate=(info>>8)==1?info&15:(info>>4)&15;
    }
    return rate;
}
/* Equivalent to ((camera-48)*rate/4+rate*12)/2, including C's
 * truncation toward zero left of center. Rates here are clamped to 0..4. */
static u8 __attribute__((noinline)) RetainedOffset(u8 camera,u8 rate){
    return ((u16)camera*rate+(camera<48?3:0))>>3;
}
static u16 SceneOffset(u8 y,u8 camera){
    static u8 cached_camera=255,cached_rate=255,offset;
    u8 rate=SceneRate(y);
    /* Faster perspective rows cannot scroll beyond the 256-pixel retained
       row. Recompose their occupied spans when the camera changes instead. */
    if(rate>4)rate=4;
    if(camera!=cached_camera||rate!=cached_rate){offset=RetainedOffset(camera,rate);cached_camera=camera;cached_rate=rate;}
    return (u16)y*128+((2<=y&&y<=9)?0:offset);
}
volatile u8 mk_world_loaded=255;
static u8 buffer_camera[2]={255,255};
static MkWorldLayer world_layers[WORLD_LAYERS];
static u16 world_addresses[WORLD_LAYERS];
static u8 world_animation_dirty[WORLD_LAYERS];
static u8 world_offsets[9],world_mode,world_run,world_run_end;
static u16 world_run_info;
static s8 world_delta[9];
static u8 world_shift[2],world_shift_line=255,world_cloud,buffer_world_cloud[2];
#if MK_SFA_BACKGROUND
static u32 world_row_source;
#endif
static void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) ShiftCamera(s8 d){
    mk_camera+=d;
    if(mk_endurance_entering)mk_entrance_x-=(s16)d*16;
    for(u8 i=0;i<2;i++){mk_x[i]-=d;mk_projectile_x[i]-=d;mk_blood_x[i]-=d;}
}
static void CameraStep(void){
    for(u8 i=0;i<2;i++)if(mk_action[i]==ACT_RUSH&&mk_fighter[i]==6)return;
    s16 d=((s16)mk_x[0]+mk_x[1])/2-56;
    if(d>2)d=2;if(d< -2)d=-2;d=d/2*2;
    if((s16)mk_camera+d<0)d=-mk_camera;if(mk_camera+d>96)d=96-mk_camera;
    for(u8 i=0;i<2;i++){if(d>mk_x[i])d=mk_x[i];if((s16)mk_x[i]-d>112)d=mk_x[i]-112;}
    ShiftCamera(d);
}
static u8 __attribute__((noinline)) WorldPhase(u8 stage,u8 layer,u8 tick){
#if MK_SFA_BACKGROUND
    if(stage>1){if(stage!=3)return 0;stage=2;}
    return (pgm_read_byte(&mk_world_packed[stage][tick>>2])>>((tick&3)*2))&3;
#else
    return pgm_read_byte(&mk_world_sequences[stage][layer][tick]);
#endif
}
static void WorldPrepare(void){
    world_shift_line=255;world_cloud=mk_game_ticks/6;
    for(u8 i=0;i<9;i++){world_offsets[i]=48+((s16)mk_camera-48)*i/4;world_delta[i]=((48+((s16)buffer_camera[back-61]-48)*i/4)&254)-(world_offsets[i]&254);}
    stage=mk_stage;world_run=pgm_read_byte(&mk_world_run_offsets[stage]);world_run_end=0;stage_pose=(mk_game_ticks/8)&31;
    memcpy_P(world_layers,mk_world_layers[stage],sizeof world_layers);
    for(u8 layer=0;layer<WORLD_LAYERS;layer++){
        u8 phase=WorldPhase(stage,layer,stage_pose);
        /* Animation changes are properties of this destination buffer, not
         * individual rows. Reuse the current phase already fetched here. */
        world_animation_dirty[layer]=phase!=WorldPhase(stage,layer,buffer_pose[back-61]&31);
        world_addresses[layer]=world_layers[layer].animation+(u16)phase*world_layers[layer].bytes-(u16)world_layers[layer].top*WORLD_STRIDE;

    }
}
static void __attribute__((noinline)) WorldSetup(void){
    if(world_shift_line==line)return;
    world_shift_line=line;
    while(line>=world_run_end){
        world_run_end=pgm_read_byte(&mk_world_runs[world_run].end);
        world_run_info=pgm_read_word(&mk_world_runs[world_run++].info);
        world_mode=world_run_info>>8;
        for(u8 layer=0;layer<WORLD_LAYERS;layer++)world_shift[layer]=world_offsets[(world_run_info>>(layer*4))&15]&254;
    }
    if(stage==2){
        u8 x=world_offsets[world_run_info&15];
        if(line>=18&&line<78)x+=(u16)world_cloud*(line<41?4:line<64?3:2);
        world_shift[0]=x&254;
    }
#if MK_SFA_BACKGROUND
    /* Reuse one address across the exposed edge and both fighter spans. */
    u16 offset=(line>=world_layers[0].top&&line<world_layers[0].bottom?world_addresses[0]:world_layers[0].base)+(u16)line*WORLD_STRIDE;
    world_row_source=MK_WORLD_SLOT+offset+world_shift[0]/2;
#endif
}
static void WorldRow(u8 lo,u8 hi){
    u8 n=(u8)(hi-lo)>>1;WorldSetup();
#if MK_SFA_BACKGROUND
    Read(world_row_source+lo/2,row,n);
#else
    for(u8 layer=0;layer<WORLD_LAYERS;layer++){
        if((!layer&&world_mode==2)||(layer&&world_mode==1))continue;
        MkWorldLayer *p=&world_layers[layer];
        u16 offset=(line>=p->top&&line<p->bottom?world_addresses[layer]:p->base)+(u16)line*WORLD_STRIDE;
        u32 a=MK_WORLD_SLOT+offset;
#if MK_SFA_BACKGROUND
        Read(a+world_shift[0]/2+lo/2,row,n);
#else
        u8 start=world_shift[layer]+lo,first=(256U-start)/2;if(first>n)first=n;
        if(!layer||world_mode==2){Read(a+start/2,row,first);if(first<n)Read(a,row+first,n-first);}
        else{u32 source=a+start/2;WalkSpiBlit(source>>16,(u16)source,row,first);if(first<n)WalkSpiBlit(a>>16,(u16)a,row+first,n-first);}
#endif
    }
#endif
}
static u8 WorldDirty(void){
    if(buffer_camera[back-61]!=mk_camera&&SceneRate(line)>4)return 1;
    if(stage==2&&line>=18&&line<78&&buffer_world_cloud[back-61]!=world_cloud)return 1;
#if !MK_SFA_BACKGROUND
    if(buffer_camera[back-61]!=mk_camera){
        WorldSetup();
        for(u8 layer=0;layer<WORLD_LAYERS;layer++){
            if((!layer&&world_mode==2)||(layer&&world_mode==1))continue;
            u8 speed=(world_run_info>>(layer*4))&15;
            if(world_delta[speed]!=scroll_delta)return 1;
        }
    }
#endif
    for(u8 i=0;i<WORLD_LAYERS;i++)if(world_animation_dirty[i]&&line>=world_layers[i].top&&line<world_layers[i].bottom)return 1;
    return 0;
}
#if MK_SFA_BACKGROUND
static u32 DirectAddress(u8 y,u8 rate){
    u8 shift=world_offsets[rate];
    if(stage==2&&y>=18&&y<78)shift+=(u16)world_cloud*(y<41?4:y<64?3:2);
    u16 offset=(y>=world_layers[0].top&&y<world_layers[0].bottom?world_addresses[0]:world_layers[0].base)+(u16)y*WORLD_STRIDE;
    return MK_WORLD_SLOT+offset+(shift&254)/2;
}
#endif
static void ReadScene(u8 y){
#if MK_SFA_BACKGROUND
    if(direct_rows[walk_front-61][y>>3]&(1<<(y&7))){Read(DirectAddress(y,SceneRate(y)),row,80);return;}
#endif
    SpiRamReadInto(walk_front,SceneOffset(y,buffer_camera[walk_front-61]),row,80);
}
