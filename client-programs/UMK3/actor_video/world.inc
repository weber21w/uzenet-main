/* Native stage planes share one reusable SPI slot; fighters stay resident. */
#include "scroll_runs.h"
volatile u8 mk_world_loaded=255;
static s16 buffer_camera[2]={32767,32767};
static MkWorldLayer world_layers[2];
static u16 world_addresses[2];
static u8 world_offsets[9],world_mode,world_run_end;
static u16 world_run;
static u16 world_run_info;
static u8 world_shift[2],world_shift_line=255;
volatile u8 mk_world_tick;
static u8 world_changed;
/* MKBKGD scroller/scroll_choose. Keep native worldtlx fractions; projected
 * packed-pixel coordinates are derived only by the compositor. */
static void CameraStep(void){
    __asm__ __volatile__(".global mk_camera_ready\nmk_camera_ready:" ::: "memory");
    s32 p=NativeX(0)+48L*65536,q=NativeX(1)+48L*65536;
    if(p>q){s32 swap=p;p=q;q=swap;}
    s16 camera=mk_camera>>16,left=p>>16,right=q>>16;
    s8 direction=0;
    if(((q-p)>>16)<=100){
        s16 center=(p+((q-p)>>1))>>16,screen=camera+159,error=center-screen;
        if(error>75||error< -75)direction=screen>left?-1:1;
    }else if(left<camera+32)direction=-1;
    else if(right>camera+287)direction=1;
    if((direction<0&&camera<=StageLeft())||(direction>0&&camera>=StageRight()))direction=0;
    if(!direction)return;
    s32 v=native_velocity[0],w=native_velocity[1];if(v<0)v=-v;if(w<0)w=-w;if(w>v)v=w;
    static const u8 speeds[9] PROGMEM={2,4,5,6,8,12,14,16,20};
    s32 speed=0x28000;
    if(v)for(u8 n=0;n<9;n++){speed=(s32)pgm_read_byte(speeds+n)*32768L;if(speed>=v)break;}
    mk_camera+=direction<0?-speed:speed;
}
static void WorldPrepare(void){
    __asm__ __volatile__(".global mk_world_clock_ready\nmk_world_clock_ready:" ::: "memory");
    world_shift_line=255;
    for(u8 i=0;i<9;i++)world_offsets[i]=48+((s16)((mk_camera-(s32)StageInitial()*65536L)>>17))*i/4;
    stage=mk_stage;world_run=pgm_read_word(&mk_world_run_offsets[stage]);world_run_end=0;
    stage_pose=0;
    Read(MK_WORLD_LAYERS+(u16)stage*sizeof world_layers,world_layers,sizeof world_layers);
    for(u8 layer=0;layer<2;layer++){
        MkWorldLayer *p=&world_layers[layer];
        u8 age=mk_world_tick?mk_world_tick-1:MK_WORLD_PERIOD-1;
        u8 phase=p->count>1?(age/p->rate+1)%p->count:0;
        stage_pose|=(u16)phase<<(layer*8);
        world_addresses[layer]=world_layers[layer].animation+(u16)phase*world_layers[layer].bytes-(u16)world_layers[layer].top*128;
    }
    u16 changed=buffer_pose[back-61]^stage_pose;
    world_changed=!!(changed&255)|(!!(changed>>8)<<1);
}
SIZE_TUNED("no-tree-forwprop") static __attribute__((noinline)) void WorldRow(u8 lo,u8 hi){
    u8 n=(hi-lo)/2;
    if(world_shift_line!=line){
        world_shift_line=line;
        while(line>=world_run_end){
            MkWorldRun next;Read(MK_WORLD_RUNS+world_run++*3,&next,3);
            world_run_end=next.end;world_run_info=next.info;
        }
        u16 info=world_run_info;world_mode=info>>8;
        for(u8 layer=0;layer<2;layer++){
            u8 speed=(info>>(layer*4))&15;
            s16 x=world_offsets[speed];
            world_shift[layer]=x&254;
        }
    }
    for(u8 layer=0;layer<2;layer++){
        if((!layer&&world_mode==2)||(layer&&world_mode==1))continue;
        MkWorldLayer *p=&world_layers[layer];
        u16 offset=(line>=p->top&&line<p->bottom?world_addresses[layer]:p->base)+(u16)line*128;
        u32 a=MK_WORLD_SLOT+offset;
        u8 start=world_shift[layer]+lo,first=(256U-start)/2;if(first>n)first=n;
        if(!layer||world_mode==2){Read(a+start/2,row,first);if(first<n)Read(a,row+first,n-first);}
        else{u32 source=a+start/2;WalkSpiBlit(source>>16,(u16)source,row,first);if(first<n)WalkSpiBlit(a>>16,(u16)a,row+first,n-first);}
    }
}
static u8 WorldDirty(void){
    for(u8 i=0;i<2;i++)if((world_changed&(1<<i))&&line>=world_layers[i].top&&line<world_layers[i].bottom)return 1;
    return 0;
}
