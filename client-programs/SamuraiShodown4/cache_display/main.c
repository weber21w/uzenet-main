/* GPL-3.0-or-later. Runtime walking/scrolling SPI compositor prototype. */
#include <uzebox.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <util/atomic.h>
#include <avr/pgmspace.h>
#include "assets.h"

extern u8 walk_palette[];
extern volatile u8 sync_phase,sync_pulse;
extern void WalkBlitRow(u8 *dst,const u8 *src,u8 bytes);
volatile u8 walk_ready,walk_error,walk_busy,walk_missed;
volatile u16 walk_presentations;
volatile u8 walk_shown[6];
typedef struct {u32 address;u8 width,height,x,y;} Actor;
static Actor actors[2];
volatile Actor walk_actors[2];
volatile u8 walk_actions[2];
static u8 actions[2];
extern u8 cache_program[];
extern const u16 cache_bg_entries[],cache_patch_entries[],cache_tail_entries[];
extern void cache_row_end(void);
u8 cache_top,cache_bottom,cache_camera;
static u8 next_top,next_bottom,line,work[96],sprite_rows[64];
static u16 program_bytes;
volatile u16 cache_bytes;
static u8 x[2]={8,112},left[2]={0,1},frame,camera=120,camera_left;

static void Read(u32 address,void *dst,u16 n){
    SpiRamReadInto(address>>16,(u16)address,dst,n);
}
static u8 Load(void){
    FATFS *fs=(FATFS *)cache_program;
    u8 *buffer=cache_program+sizeof(FATFS);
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
    return 0;
}
/* Scripted demonstration, one step per completed scene; no hit logic. */
static void Poses(void){
    walk_busy=1;
    next_top=178;next_bottom=48;program_bytes=0;
    for(u8 i=0;i<2;i++){
        u8 step=(frame+i*16)&31,pose=0,lift=0,flip=left[i];
        Actor *a=&actors[i];
        actions[i]=0;
        if(step<8){
            a->address=WALK_SPRITE_OFFSET+(u32)(i*8+(frame&3)*2+flip)*WALK_POSE_BYTES;
            a->width=32;a->height=88;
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
                lift=rise*(11-rise); /* 0,10,18,24,28,30 pixels */
                pose=(t==0||t==11)?4:(i?14:33);
                if(t>=4&&t<=7)pose=i?50:40;
            }else actions[i]=4;
            flip=x[i]>x[1-i];
            u16 record=((i?129:0)+pose)*2+flip;
            Read(WALK_DIRECTORY_OFFSET+(u32)record*12,work,12);
            a->address=*(u32 *)work;
            a->width=work[8];a->height=work[9];
        }
        s16 px=(s16)x[i]+16-a->width/2;
        if(px<0)px=0;
        if(px>160-a->width)px=160-a->width;
        a->x=px&~1;
        a->y=169-a->height-lift;
        if(a->y<next_top)next_top=a->y;
        if(a->y+a->height>next_bottom)next_bottom=a->y+a->height;
    }
    if(next_top<48)next_top=48;
    if(next_bottom>178)next_bottom=178;
    walk_busy=0;
}
static u16 Entry(const u16 *table,u8 count){return pgm_read_word(table+count);}
static void Word(u8 *n,u16 address){work[(*n)++]=address;work[(*n)++]=address>>8;}
/* Build an SRAM scanout program in SPI staging RAM. Each row contains only
 * trimmed sprite rectangles plus jump addresses; background-only runs remain
 * live SPI reads. Every non-tail run has at least two packed pixel pairs. */
static void Row(void){
    walk_busy=1;
    u8 lo[2]={80,80},hi[2]={0,0},count=0;
    for(u8 i=0;i<2;i++){
        Actor *a=&actors[i];
        if(line<a->y||line>=(u16)a->y+a->height)continue;
        u8 stride=a->width/2;
        Read(a->address+(u16)(line-a->y)*stride,sprite_rows+i*32,stride);
        for(u8 j=0;j<stride;j++)if(sprite_rows[i*32+j]){
            u8 p=a->x/2+j;
            if(p<lo[count])lo[count]=p;
            hi[count]=p+1;
        }
        if(hi[count]>lo[count]){
            if(lo[count]<2)lo[count]=0;
            if(hi[count]>78)hi[count]=80;
            if(hi[count]-lo[count]<2){
                if(hi[count]<80)hi[count]++;else lo[count]--;
            }
            count++;
        }
    }
    if(count==2){
        if(lo[1]<lo[0]){u8 t=lo[0];lo[0]=lo[1];lo[1]=t;t=hi[0];hi[0]=hi[1];hi[1]=t;}
        if(lo[1]<=hi[0]+1){if(hi[1]>hi[0])hi[0]=hi[1];count=1;}
    }
    u8 data[2],p=16;
    for(u8 k=0;k<count;k++){
        data[k]=p;u8 length=hi[k]-lo[k];
        Read(WALK_BG_OFFSET+(u16)line*200+camera/2+lo[k],work+p,length);
        for(u8 i=0;i<2;i++){
            Actor *a=&actors[i];
            if(line<a->y||line>=(u16)a->y+a->height)continue;
            u8 left=a->x/2;if(left<lo[k])left=lo[k];
            u8 right=(a->x+a->width)/2;if(right>hi[k])right=hi[k];
            if(right>left)WalkBlitRow(work+p+left-lo[k],sprite_rows+i*32+left-a->x/2,right-left);
        }
        p+=length;
    }
    u8 n=0;
    if(!count)Word(&n,Entry(cache_tail_entries,80));
    else{
        if(lo[0])Word(&n,Entry(cache_bg_entries,lo[0]));
        else{Word(&n,Entry(cache_patch_entries,hi[0])|0x8000);work[n++]=work[data[0]];}
        for(u8 k=0;k<count;k++){
            u8 length=hi[k]-lo[k];
            if(lo[k]>(k?hi[k-1]:0)){
                work[n++]=work[data[k]];
                Word(&n,Entry(cache_patch_entries,length));
            }
            for(u8 j=1;j<length;j++)work[n++]=work[data[k]+j];
            if(k+1<count)Word(&n,Entry(cache_bg_entries,lo[k+1]-hi[k]));
            else if(hi[k]<80)Word(&n,Entry(cache_tail_entries,80-hi[k]));
            else Word(&n,(u16)cache_row_end);
        }
    }
    if(program_bytes+n>3072){walk_error=7;walk_busy=0;return;}
    SpiRamWriteFrom(60,program_bytes,work,n);program_bytes+=n;
    walk_busy=0;line++;
}
static void Present(void){
    walk_busy=1;
    SpiRamReadInto(60,0,cache_program,program_bytes);
    cache_top=next_top;cache_bottom=next_bottom;cache_camera=camera/2;
    cache_bytes=program_bytes;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        walk_shown[0]=x[0];walk_shown[1]=x[1];
        walk_shown[2]=left[0];walk_shown[3]=left[1];
        walk_shown[4]=frame;walk_shown[5]=camera;
        for(u8 i=0;i<2;i++){walk_actors[i]=actors[i];walk_actions[i]=actions[i];}
        walk_presentations++;
    }
    walk_busy=0;
    __asm__ __volatile__(".global walk_presented\nwalk_presented:");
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
/* Leave eleven whole scanlines before active video for a complete dirty row.
 * The emulator deadline guard is checked across the full action sequence.
 * Interrupts stay enabled to preserve sync/controller service. */
static u8 TimeForRow(void){
    return sync_phase==0||sync_pulse<=24||sync_pulse>=228;
}
int main(void){
    walk_error=Load();
    if(walk_error)for(;;)WaitVsync(1);
    Poses();line=next_top;
    while(line<next_bottom&&!walk_error)Row();
    if(walk_error)for(;;)WaitVsync(1);
    Present();
    while(sync_phase!=0);
    ClearVsyncFlag();walk_ready=1;
    u8 start=1,pending=0;
    for(;;){
        WaitVsync(1);
        if(pending){Present();pending=0;start=1;}
        if(start){Poses();line=next_top;start=0;}
        while(TimeForRow()){
            Row();
            if(walk_error)for(;;)WaitVsync(1);
            if(line==next_bottom){pending=1;break;}
        }
    }
}
