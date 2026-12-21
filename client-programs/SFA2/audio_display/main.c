/* GPL-3.0-or-later. Runtime walking/scrolling SPI compositor prototype. */
#include <uzebox.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <util/atomic.h>
#include "assets.h"
#include "bus.h"
extern void AudioStart(void),AudioEffect(void),MbAdpcmVsyncService(void);

extern u8 walk_palette[],walk_cache[];
extern volatile u8 sync_phase,sync_pulse;
extern void WalkSpiBlit(u8 bank,u16 address,u8 *dst,u8 bytes);
volatile u8 walk_ready,walk_error,walk_busy,walk_missed;
volatile u16 walk_front=61,walk_presentations;
/* Published state belongs to the displayed buffer, for emulator inspection. */
volatile u8 walk_shown[6]; /* x0, x1, left0, left1, frame, camera */
static u16 back=62;
/* Independent stage copies: only old/new fighter rectangles are repaired. */
typedef struct {u16 x;u8 y,width,height;} Rect;
static Rect history[2][2],current[2];
#if WALK_HEIGHT == 128
/* Two displayed-buffer histories plus the scene under construction.
 * Bounds are relative to each pose, rounded out to packed pixel pairs. */
static u8 bounds[3][2][WALK_HEIGHT][2];
#endif
u8 walk_scanrows[WALK_HEIGHT*3+3];
typedef struct {u32 address;u8 width,height,x,y;} Actor;
static Actor actors[2];
volatile Actor walk_actors[2];
volatile u8 walk_actions[2];
static u8 actions[2];
static u8 row[200],line;
static u8 x[2]={8,112},left[2]={0,1},frame,camera=120,camera_left;

static void Read(u32 address,void *dst,u16 n){
    AudioRead(address,dst,n);
}
static u8 Load(void){
    FATFS *fs=(FATFS *)walk_cache;
    u8 *buffer=walk_cache+sizeof(FATFS);
    UINT got;u32 address=0;
    if(pf_mount(fs)!=FR_OK)return 1;
    if(SpiRamInitGetSize()<64)return 2;
    if(pf_open("SFA2.UZE")!=FR_OK)return 3;
    if(fs->fsize!=61952UL+WALK_ASSET_BYTES)return 4;
    if(pf_lseek(61952UL)!=FR_OK)return 6;
    while(address<WALK_ASSET_BYTES){
        u16 n=(WALK_ASSET_BYTES-address)>128?128:(WALK_ASSET_BYTES-address);
        if(pf_read(buffer,n,&got)!=FR_OK||got!=n)return 5;
        SpiRamWriteFrom(address>>16,(u16)address,buffer,n);address+=n;
    }
    Read(0,walk_palette,16);
    for(u16 a=0;a<WALK_STAGE_BYTES;a+=128){
        Read(WALK_BG_OFFSET+a,walk_cache,128);
        SpiRamWriteFrom(61,a,walk_cache,128);
        SpiRamWriteFrom(62,a,walk_cache,128);
    }
    /* HUD addresses never move; initialize them once. */
    for(u8 y=0;y<WALK_HEIGHT;y++){
        if(y>=WALK_TOP&&y<WALK_BOTTOM)continue;
        u16 address=WALK_HUD_OFFSET+(u16)(y<WALK_TOP?y:y-(WALK_BOTTOM-WALK_TOP))*80;
        u8 *p=walk_scanrows+(u16)y*3;
        *p++=0;*p++=address>>8;*p=address;
    }
    return 0;
}
/* Scripted demonstration, one step per completed scene; no hit logic. */
static void Poses(void){

    for(u8 i=0;i<2;i++){
        u8 step=(frame+i*16)&31,pose=0,lift=0,flip=left[i];
        Actor *a=&actors[i];
        u16 bounds_index;
        actions[i]=0;
        if(step<8){
            a->address=WALK_SPRITE_OFFSET+(u32)(i*8+(frame&3)*2+flip)*WALK_POSE_BYTES;
            a->width=32;a->height=WALK_SPRITE_HEIGHT;
            bounds_index=i*8+(frame&3)*2+flip;
        }else{
            if(step<13){
                actions[i]=1;
                if(step==9||step==11)pose=i?16:6;
                if(step==10)pose=i?17:7;
            }else if(step<18){
                actions[i]=2;
                if(step==14||step==16)pose=i?20:10;
                if(step==15)pose=i?21:11;
            }else if(step<30){
                actions[i]=3;
                u8 t=step-18;
                /* Symmetric arc: launch, apex with an aerial kick, landing. */
                u8 rise=t<6?t:11-t;
                lift=(u16)rise*(11-rise)*WALK_HEIGHT/192; /* 0,10,18,24,28,30 pixels */
                pose=(t==0||t==11)?4:(i?14:33);
                if(t>=4&&t<=7)pose=i?50:40;
            }else actions[i]=4;
            flip=x[i]>x[1-i];
            u16 record=((i?129:0)+pose)*2+flip;
            Read(WALK_DIRECTORY_OFFSET+(u32)record*12,walk_cache,12);
            a->address=*(u32 *)walk_cache;
            a->width=walk_cache[8];a->height=walk_cache[9];
            bounds_index=16+record;
        }
#if WALK_HEIGHT == 128
        Read(WALK_BOUNDS_OFFSET+(u32)bounds_index*WALK_HEIGHT*2,bounds[2][i],(u16)a->height*2);
#endif
        s16 px=(s16)x[i]+16-a->width/2;
        if(px<0)px=0;
        if(px>160-a->width)px=160-a->width;
        a->x=px&~1;
        a->y=WALK_FEET-a->height-lift;
        current[i].x=camera+a->x;current[i].y=a->y;
        current[i].width=a->width;current[i].height=a->height;
    }

}
static void Span(u16 start,u16 end){
    u8 bytes=(end-start)/2;
    u16 offset=(u16)line*200+start/2;
    Read(WALK_BG_OFFSET+offset,row,bytes);
    for(u8 i=0;i<2;i++){
        Rect *r=&current[i];Actor *a=&actors[i];
        if(line<r->y||line>=(u16)r->y+r->height)continue;
        u16 sprite_left=r->x,sprite_right=r->x+r->width;
#if WALK_HEIGHT == 128
        u8 *edge=bounds[2][i][line-r->y];
        if(edge[0]==edge[1])continue;
        sprite_left=r->x+edge[0];sprite_right=r->x+edge[1];
#endif
        u16 left=sprite_left>start?sprite_left:start;
        u16 right=sprite_right;if(right>end)right=end;
        if(right<=left)continue;
        u8 n=(right-left)/2;
        u32 address=a->address+(u16)(line-r->y)*(a->width/2)+(left-r->x)/2;
        AudioBlit(address,row+(left-start)/2,n);
    }
    AudioWrite(back,offset,row,bytes);
}
static void Row(void){

    u16 lo[2],hi[2];
    for(u8 i=0;i<2;i++){
        Rect *old=&history[back-61][i],*now=&current[i];
        lo[i]=400;hi[i]=0;
        if(line>=now->y&&line<(u16)now->y+now->height){
#if WALK_HEIGHT == 128
            u8 *edge=bounds[2][i][line-now->y];
            if(edge[0]!=edge[1]){lo[i]=now->x+edge[0];hi[i]=now->x+edge[1];}
#else
            lo[i]=now->x;hi[i]=now->x+now->width;
#endif
        }
        if(old->width&&line>=old->y&&line<(u16)old->y+old->height){
#if WALK_HEIGHT == 128
            u8 *edge=bounds[back-61][i][line-old->y];
            if(edge[0]!=edge[1]){
                if(old->x+edge[0]<lo[i])lo[i]=old->x+edge[0];
                if(old->x+edge[1]>hi[i])hi[i]=old->x+edge[1];
            }
#else
            if(old->x<lo[i])lo[i]=old->x;
            if(old->x+old->width>hi[i])hi[i]=old->x+old->width;
#endif
        }
    }
    /* Merge overlapping dirty spans; restore from clean art before drawing
     * both actors in priority order, including partial sprite intersections. */
    if(hi[0]>lo[0]&&hi[1]>lo[1]&&lo[0]<=hi[1]&&lo[1]<=hi[0]){
        Span(lo[0]<lo[1]?lo[0]:lo[1],hi[0]>hi[1]?hi[0]:hi[1]);
    }else{
        if(hi[0]>lo[0])Span(lo[0],hi[0]);
        if(hi[1]>lo[1])Span(lo[1],hi[1]);
    }
    line++;
}
static void ScanRows(void){
    u8 *p=walk_scanrows+WALK_TOP*3;
    u16 address=WALK_TOP*200+camera/2;
    u8 bank=walk_front;
    for(u8 y=WALK_TOP;y<WALK_BOTTOM;y++){
        *p++=bank;*p++=address>>8;*p++=address;
        address+=200;
    }
}
static void Present(void){
    walk_busy=1;

    for(u8 i=0;i<2;i++)history[back-61][i]=current[i];
#if WALK_HEIGHT == 128
    for(u8 i=0;i<2;i++)
        memcpy(bounds[back-61][i],bounds[2][i],(u16)actors[i].height*2);
#endif
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        u16 old=walk_front;walk_front=back;back=old;
        walk_shown[0]=x[0];walk_shown[1]=x[1];
        walk_shown[2]=left[0];walk_shown[3]=left[1];
        walk_shown[4]=frame;walk_shown[5]=camera;
        for(u8 i=0;i<2;i++){walk_actors[i]=actors[i];walk_actions[i]=actions[i];}
        walk_presentations++;
    }
    ScanRows();

    walk_busy=0;
    __asm__ __volatile__(".global walk_presented\nwalk_presented:");
    line=WALK_TOP;
    for(u8 i=0;i<2;i++){
        u8 step=(frame+i*16)&31;
        if(step<8||(step>=18&&step<30))x[i]+=left[i]?-2:2;
        if(x[i]==0)left[i]=0;
        if(x[i]==128)left[i]=1;
    }
    camera+=camera_left?-2:2;
    if(camera==0)camera_left=0;
    if(camera==240)camera_left=1;
    frame=(frame+1)&31;
}
/* Leave four whole scanlines before active video for a complete work unit.
 * The emulator deadline guard is checked across the full action sequence.
 * Interrupts stay enabled to preserve sync/controller service. */
static u8 TimeForRow(void){
    return sync_phase==0||sync_pulse<=(252-FIRST_RENDER_LINE-WALK_HEIGHT)||sync_pulse>=(252-FIRST_RENDER_LINE+(WALK_HEIGHT==128?5:7));
}
int main(void){
    walk_error=Load();
    if(walk_error)for(;;)WaitVsync(1);
    Poses();
    line=WALK_TOP;
    while(line<WALK_BOTTOM)Row();
    Present();
    /* SD load duration varies. Enabling midway through the active window
     * would start a full raster too late and wrap the sync counter. */
    while(sync_phase!=0);
    ClearVsyncFlag();
    AudioStart();
    walk_ready=1;
    u8 poses_pending=1;
    for(;;){
        WaitVsync(1);
        u8 presented=0;
        /* Prepare the next back buffer in unused blanking time, but publish
         * at most once per video field so no animation state is skipped. */
        while(TimeForRow()){
            if(line==WALK_BOTTOM){
                if(presented)break;
                Present();presented=1;poses_pending=1;
            }else if(poses_pending){
                if((frame&3)==0)AudioEffect();
                Poses();poses_pending=0;
            }else Row();
        }
    }
}
