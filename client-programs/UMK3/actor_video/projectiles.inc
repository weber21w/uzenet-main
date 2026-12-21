#include "psx_assets.h"
/* Small independent shots reuse SFA2's SPI blitter and buffer history. */
static u8 shot_bounds[4][2],old_shot_bounds[2][4][2];
/* Native air shots and sky ice can begin above/below the viewport. Keep
 * signed screen roots through dirty bounds and source-row selection. */
static s16 old_shot_y[2][4];
static u8 old_shot_height[2][4];
static s16 shot_draw_x[4];
static s16 shot_draw_y[4];
static u8 shot_draw_flip[4],shot_draw_count,shot_dirty,draw_clone_first;
static s16 PsxRootX(u8);
typedef struct __attribute__((packed)){u16 picture;s16 x,y;} CloneStamp;
_Static_assert(sizeof(CloneStamp)==6,"Frozen-copy identity layout");
static CloneStamp clone_stamps[2][2];
_Static_assert(sizeof(FATFS)+80<=128,"Projectile draw cache overlaps frozen shading");

volatile s8 mk_draw_air[2];
static void ProjectilePrepare(void){
    shot_draw_count=0;shot_dirty=3;draw_clone_first=clone_first;
    for(u8 i=0;i<4;i++){
        shot_bounds[i][0]=shot_bounds[i][1]=0;
        shot_draw[i].width=shot_draw[i].height=0;
        s16 left,top;
        if(i<2){
            shot_draw_flip[i]=mk_projectile_flip[i];
            u8 kind=ShotKind(i);if(kind==255)continue;
            u32 a=ShotRoot(kind)+(u16)ShotPhase(i)*11;
            Read(a,&shot_draw[i],6);
            struct __attribute__((packed)){s16 x;s8 y;} origin;Read(a+6,&origin,3);
            s16 dx=mk_projectile_flip[i]?-origin.x-(s16)ShotWidth(i)*2:origin.x;
            left=((mk_projectile_x[i]-(s16)(mk_camera>>16)+dx)>>1)&~1;
            top=114+(s16)mk_projectile_y[i]*2/3+origin.y;
            s16 skip=0;
            if(mk_projectile[i]==18){
                skip=(((PsxRootX(i)-(s16)(mk_camera>>16))>>1)&~1)-left;
                if(mk_projectile_flip[i])skip=ShotWidth(i)-skip;
                skip=skip<0?0:skip>ShotWidth(i)?ShotWidth(i):skip;
            }
            shot_skip[i]=skip;
        }else{
            volatile MkClone *c=&mk_clone[i-2];if(!c->age)goto clone_compare;
            u16 image=c->picture;u8 face=image>>15;MkCombatPose p;
            Read(PsxOwnAddress(1,psx_directories)+(image&0x7fff)*sizeof p,&p,sizeof p);
            shot_draw[i].offset=p.offset;shot_draw[i].width=p.width;shot_draw[i].height=p.height;
            shot_draw_flip[i]=face;
            left=(((s16)(c->x>>16)-(s16)(mk_camera>>16)-48)>>1)&~1;
            left+=face?48-p.width-p.x:p.x;
            top=38+p.y+(s16)(c->y>>16)*2/3;
        }
        shot_draw_count=i+1;
        s16 right=left+ShotWidth(i);shot_draw_x[i]=left;shot_draw_y[i]=top;
        left&=~1;right=(right+1)&~1;
        left=left<0?0:left>160?160:left;right=right<0?0:right>160?160:right;
        shot_bounds[i][0]=left;shot_bounds[i][1]=right;
clone_compare:
        if(i>=2){
            u8 p=i-2;
            CloneStamp current={mk_clone[p].age?mk_clone[p].picture:65535,shot_draw_x[i],shot_draw_y[i]};
            if(StampUpdate(&clone_stamps[back-61][p],&current))shot_dirty|=1<<i;
        }
    }
}
static void ProjectileBounds(u8 *lo,u8 *hi){

    for(u8 i=0;i<4;i++)if(shot_dirty&(1<<i))for(u8 old=0;old<2;old++){
        s16 top=old?old_shot_y[back-61][i]:shot_draw_y[i];
        u8 height=old?old_shot_height[back-61][i]:ShotHeight(i);
        if(line<top||line>=top+height)continue;
        u8 *b=old?old_shot_bounds[back-61][i]:shot_bounds[i];
        if(b[0]==b[1])continue;
        if(*lo>b[0])*lo=b[0];if(*hi<b[1])*hi=b[1];
    }
}
static void FrozenBlit(u32 a,u8 *dst,u8 n);
static void ProjectileBlit(u8 lo,u8 hi,u8 clones){

    if(clones&&shot_draw_count<=2)return;
    for(u8 n=clones?2:0;n<(clones?4:2);n++){
        u8 i=clones?n^draw_clone_first:n;if(!ShotHeight(i))continue;
        s16 top=shot_draw_y[i];if(line<top||line>=top+ShotHeight(i))continue;
        s16 x=shot_draw_x[i];
        u8 width=ShotWidth(i),height=ShotHeight(i);
        /* Shot art keeps both orientations; clones show fighter pictures. */
        u8 clone=i>=2,face=shot_draw_flip[i],skip=clone?0:shot_skip[i],front=face?0:skip;
        RowBlit(shot_draw[i].offset+(clone?0:(u16)face*width*height/2)+(u16)(line-top)*(width/2)+front/2,x+front,width-skip,lo,hi,clone|(clone&face)<<1);
    }
}
static void FrozenBlit(u32 a,u8 *dst,u8 n){
    /* Loader scratch is free while the arena is resident. No extra SRAM buffer. */
    static const u8 ice[16] PROGMEM={0,1,3,3,3,3,3,3,3,3,3,3,3,3,3,15};
    /* n&128 mirrors a fighter picture, like WalkSpiBlitMirror. */
    u8 mirror=n&128;n&=127;
    u8 *scratch=walk_cache+sizeof(FATFS);Read(a,scratch,n);
    for(u8 j=0;j<n;j++){
        u8 b=scratch[j];if(mirror)b=(b<<4)|(b>>4);
        u8 h=b>>4,l=b&15,*q=dst+(mirror?n-1-j:j),d=*q;
        if(h)d=(d&15)|(pgm_read_byte(&ice[h])<<4);
        if(l)d=(d&240)|pgm_read_byte(&ice[l]);
        *q=d;
    }
}
