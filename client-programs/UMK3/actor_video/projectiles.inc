#include "psx_assets.h"
/* Small independent shots reuse SFA2's SPI blitter and buffer history. */
static u8 shot_bounds[SHOT_DRAW_SLOTS][2];
/* Active actor spans occupy444 bytes. Their remaining68-byte scratch tail
 * holds both framebuffers' projectile history while fights are rendered. */
typedef struct __attribute__((packed)){u8 bounds[2];s16 y;u8 height;} ShotHistory;
#define shot_history ((ShotHistory (*)[SHOT_DRAW_SLOTS])(bounds+PROJECTILE_HISTORY_OFFSET))
_Static_assert(sizeof(ShotHistory)==5,"Projectile history ABI");
_Static_assert(PROJECTILE_HISTORY_OFFSET+2*SHOT_DRAW_SLOTS*sizeof(ShotHistory)<=sizeof(bounds),"Projectile history exceeds inactive sector scratch");
static s16 shot_draw_x[SHOT_DRAW_SLOTS],shot_draw_y[SHOT_DRAW_SLOTS];
/* flags: face bit0, frozen clone bit1. */
static u8 shot_draw_flip[SHOT_DRAW_SLOTS],shot_dirty;
static u8 old_clone_slots[2],draw_clone_first;
static s16 PsxRootX(u8);
typedef struct __attribute__((packed)){u16 picture;s16 x,y;} CloneStamp;
_Static_assert(sizeof(CloneStamp)==6,"Frozen-copy identity layout");
static CloneStamp clone_stamps[2][2];
_Static_assert(sizeof(FATFS)+80<=128,"Projectile draw cache overlaps frozen shading");

volatile s8 mk_draw_air[2];
static void ProjectilePrepare(void){
    shot_dirty=(1<<SHOT_DRAW_SLOTS)-1;draw_clone_first=clone_first;
    u8 bomb=0,clone_slots=0;
    for(u8 i=0;i<SHOT_DRAW_SLOTS;i++){
        shot_bounds[i][0]=shot_bounds[i][1]=0;
        shot_draw[i].width=shot_draw[i].height=0;
        s16 left,top,x,y;u8 face,kind,phase,clone=0,p=i-2;
        if(i<2){
            kind=ShotKind(i);if(kind==255)continue;
            phase=ShotPhase(i);face=mk_projectile_flip[i];x=mk_projectile_x[i];y=mk_projectile_y[i];
        }else if(p<2&&mk_clone[p].age){clone=1;face=mk_clone[p].picture>>15;}
        else if(p<2&&mk_action[p]==ACT_SHOT&&(kind=PsxCastRule(p)->frames>>24)){
            /* Both record0 and terminal record39 are empty. Entry age0
               may underflow into the same empty terminal record. */
            phase=mk_action_tick[p]-1;
            if(phase>=PSX_FORMING_FIELDS)phase=PSX_FORMING_FIELDS-1;
            face=attack_facing[p];x=mk_cast_x[p];y=mk_cast_y[p];
        }
        else{
            while(bomb<2&&!mk_bomb[bomb].age)bomb++;
            if(bomb==2)continue;
            MkBomb *b=&mk_bomb[bomb++];
            u8 age=b->age-1;face=b->flags&1;x=b->x;y=b->y;
            if(age<=PSX_BOMB_FIELDS){kind=15;phase=age<2?0:1+((age-2)/3)%10;}
            else{kind=10;phase=(age-PSX_BOMB_FIELDS-1)/4;y+=PSX_BOMB_EXPLOSION_DROP;}
        }
        if(clone){
            MkClone *c=&mk_clone[p];u16 image=c->picture;MkCombatPose pose;
            Read(PsxOwnAddress(1,psx_directories)+(image&0x7fff)*sizeof pose,&pose,sizeof pose);
            shot_draw[i].offset=pose.offset;shot_draw[i].width=pose.width;shot_draw[i].height=pose.height;
            left=(((s16)(c->x>>16)-(s16)(mk_camera>>16)-48)>>1)&~1;
            left+=face?48-pose.width-pose.x:pose.x;
            top=38+pose.y+(s16)(c->y>>16)*2/3;
        }else{
            u32 a=ShotRoot(kind)+(u16)phase*11;
            /* No row is being composed during Prepare. Reuse its tail for
               one complete directory read, including the native origin. */
            typedef struct __attribute__((packed)){PsxShotDraw draw;s16 x;s8 y;} ShotRecord;
            ShotRecord *record=(ShotRecord *)(row+60);
            Read(a,record,9);shot_draw[i]=record->draw;
            if(!ShotHeight(i))continue;
            s16 dx=face?-record->x-(s16)ShotWidth(i)*2:record->x;
            left=((x-(s16)(mk_camera>>16)+dx)>>1)&~1;
            top=114+y*2/3+record->y;
            if(i<2){
                s16 skip=0;
                if(mk_projectile[i]==18){
                    skip=(((PsxRootX(i)-(s16)(mk_camera>>16))>>1)&~1)-left;
                    if(face)skip=ShotWidth(i)-skip;
                    skip=skip<0?0:skip>ShotWidth(i)?ShotWidth(i):skip;
                }
                shot_skip[i]=skip;
            }
        }
        shot_draw_flip[i]=face|(clone<<1);
        s16 right=left+ShotWidth(i);shot_draw_x[i]=left;shot_draw_y[i]=top;
        left&=~1;right=(right+1)&~1;
        left=ScreenClip(left);right=ScreenClip(right);
        shot_bounds[i][0]=left;shot_bounds[i][1]=right;
        if(clone){
            CloneStamp current={mk_clone[p].picture,shot_draw_x[i],shot_draw_y[i]};
            clone_slots|=1<<i;
            if(!StampUpdate(&clone_stamps[back-61][p],&current)&&(old_clone_slots[back-61]&(1<<i)))shot_dirty&=~(1<<i);
        }
    }
    old_clone_slots[back-61]=clone_slots;
    for(u8 i=0;i<SHOT_DRAW_SLOTS;i++)if(!ShotHeight(i)&&!shot_history[back-61][i].height)shot_dirty&=~(1<<i);
}
static void ProjectileBounds(u8 *lo,u8 *hi){
    for(u8 i=0;i<SHOT_DRAW_SLOTS;i++)if(shot_dirty&(1<<i))for(u8 old=0;old<2;old++){
        s16 top=old?shot_history[back-61][i].y:shot_draw_y[i];
        u8 height=old?shot_history[back-61][i].height:ShotHeight(i);
        if(line<top||line>=top+height)continue;
        u8 *b=old?shot_history[back-61][i].bounds:shot_bounds[i];
        if(b[0]==b[1])continue;
        if(*lo>b[0])*lo=b[0];if(*hi<b[1])*hi=b[1];
    }
}
static void FrozenBlit(SpiAddress a,u8 *dst,u8 n);
static void ProjectileBlit(u8 lo,u8 hi,u8 clones){
    /* An ordinary live shot always dirties its slot. Clean frozen copies
       still redraw over changing actors, so their pass cannot use this gate. */
    if(!clones&&!shot_dirty)return;
    u8 end=clones?4:SHOT_DRAW_SLOTS;
    for(u8 n=clones?2:0;n<end;n++){
        u8 i=clones?n^draw_clone_first:n;
        if(!ShotHeight(i))continue;
        u8 flags=shot_draw_flip[i],clone=(flags>>1)&1;
        if(clone!=clones)continue;
        s16 top=shot_draw_y[i];if(line<top||line>=top+ShotHeight(i))continue;
        s16 x=shot_draw_x[i];
        u8 width=ShotWidth(i),height=ShotHeight(i);
        u8 face=flags&1,skip=i<2?shot_skip[i]:0,front=face?0:skip;
        RowBlit(shot_draw[i].offset+(u16)(line-top)*(width/2)+skip/2,x+front,width-skip,lo,hi,clone|(face<<1));
    }
}
static void FrozenBlit(SpiAddress a,u8 *dst,u8 n){
    /* Loader scratch is free while the arena is resident. No extra SRAM buffer. */
    const u8 *ice=runtime_rules+MK_RULE_ICE;
    /* n&128 mirrors a fighter picture, like WalkSpiBlitMirror. */
    u8 mirror=n&128;n&=127;
    u8 *scratch=walk_cache+sizeof(FATFS);Read(a,scratch,n);
    for(u8 j=0;j<n;j++){
        u8 b=scratch[j];if(mirror)b=(b<<4)|(b>>4);
        u8 h=b>>4,l=b&15,*q=dst+(mirror?n-1-j:j),d=*q;
        if(h)d=(d&15)|(ice[h]<<4);
        if(l)d=(d&240)|ice[l];
        *q=d;
    }
}
