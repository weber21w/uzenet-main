/* Native integer PS1 geometry; keep scaling/rounding ahead of the shared
 * contact loop. Rendered/cropped pixel extents never become hurt boxes. */
#include "psx_collision_assets.h"
typedef struct {s16 left,top,right,bottom;} PsxBox;
static PsxPicture PsxPictureAt(u8,u8);
/* Debug snapshots live until the next compositor pass. Reuse its idle row
 * scratch during simulation instead of taking 52 bytes from the AVR stack. */
/* Foreground-only scratch. Publish complete snapshots at the barriers below;
 * the video/audio IRQs never access this buffer. */
#define mk_hurt_box ((PsxBox *)row)
#define mk_attack_box ((PsxBox *)(row+16))
#define mk_collision_frame ((u16 *)(row+32))
#define mk_collision_root ((s16 (*)[2])(row+36))
#define mk_attack_root ((s16 (*)[2])(row+44))

#define ShotRoot(kind) SpiLong(PSX_SHOT_ROOTS,kind)
static s16 PsxRootX(u8 i){return (s16)mk_x[i]*2+48+(position_fraction[i]>>3);}
/* Pixels from i's root to the left (0) or right (1) edge of the stage. */
static __attribute__((noinline)) s16 WallGap(u8 i,u8 right){s16 x=PsxRootX(i);return right?StageRight()+319-x:x-StageLeft();}
static __attribute__((noinline)) u8 NearWall(u8 i,s16 gap){return WallGap(i,0)<gap||WallGap(i,1)<gap;}
static __attribute__((noinline)) u16 PsxDistance(void){
    s16 gap=PsxRootX(0)-PsxRootX(1);return gap<0?-gap:gap;
}
/* Height relative to standing: zero on the ground, negative above it. */
static __attribute__((noinline)) u8 PsxUsesPropY(u8 i){
    return (react_edge[i]&32)||mk_reaction[i]||PsxControlled(i)||mk_action[i]==ACT_THROW||mk_action[i]==ACT_THROWN||mk_air_chain[i];
}
static __attribute__((noinline)) s16 PsxLift(u8 i){
    extern s16 mk_prop_y[2];
    s16 y;
    if((mk_action[i]==ACT_FROZEN&&mk_prop_y[i])||PsxUsesPropY(i))y=mk_prop_y[i];
    else if(mk_native_jump[i])y=mk_native_y[i];
    else{u8 h=mk_launch_height[i]?mk_launch_height[i]:mk_jump_height[i];y=-((u16)h*3/2);}
    return y;
}
/* Y fraction the current jump field has gained but not yet stored. */
/* A jump's 16.16 Y after field n+1, from source_movement's flight(). */
#define JumpFlight(n) ((s32)SpiLong(PSX_JUMP_TABLE,n))
static __attribute__((noinline)) u16 JumpCarry(u8 i){
    u8 n=mk_movement_step[i];
    return mk_native_jump[i]&&n&&n<=mk_jump_fields[i]?(u16)JumpFlight(n-1):0;
}
static s16 PsxRootY(u8 i){return PsxLift(i)-(s16)psx_ground[PsxOwnSlot(i)];}
static inline __attribute__((always_inline)) u8 PsxAboveUppercut(u8 i){return PsxLift(i)<-68;}
/* Object pictures persist between MKOS process visits. These bytes are clear
 * of FATFS/frozen shading, projectile draw cache, and the input FIFO. */
_Static_assert(sizeof(FATFS)+80<=128,"Frozen shading overlaps process/projectile cache");
#define dispatch_pose ((u16 *)(walk_cache+140))
#define dispatch_face (walk_cache+144)
#define react_pending (walk_cache+146)
#define dispatch_first (walk_cache[148])
#define dispatch_hit (walk_cache[149])
__asm__(".global mk_dispatch_pose\n.set mk_dispatch_pose, walk_cache+140\n"
        ".global mk_dispatch_face\n.set mk_dispatch_face, walk_cache+144\n"
        ".global mk_react_pending\n.set mk_react_pending, walk_cache+146\n"
        ".global mk_dispatch_first\n.set mk_dispatch_first, walk_cache+148");
static void PsxObjectPicture(u8 i,u8 current){
    PsxPicture p=PsxPictureAt(i,current);dispatch_pose[i]=p.faceid&0x7fff;dispatch_face[i]=p.faceid>>15;
}
static PsxBox PsxImageBox(u8 slot,u16 picture){
    PsxBox b;Read(PsxOwnAddress(slot,psx_hurt_directories)+(picture&0x7fff)*8,&b,8);
    if(picture&0x8000){s16 left=-b.right;b.right=-b.left;b.left=left;}
    return b;
}
SIZE_TUNED("no-tree-slsr") static PsxBox PsxHurt(u8 i,u8 flags){
    u16 frame=dispatch_pose[i];
    PsxBox b=PsxImageBox(PsxOwnSlot(i),frame|((u16)dispatch_face[i]<<15));
    if(flags&1){s16 w=b.right-b.left,shrink=(w>>2)+(w>>3);b.left+=shrink;b.right-=shrink;}
    s16 x=PsxRootX(i),y=PsxRootY(i);
    b.left+=x;b.right+=x;b.top+=y;b.bottom+=y;
    if(!(flags&128)){mk_collision_frame[i]=frame;mk_hurt_box[i]=b;mk_collision_root[i][0]=x;mk_collision_root[i][1]=y;}
    __asm__ __volatile__("" ::: "memory");
    return b;
}
/* MKUTIL get_my_height measures from global ground_y to highest_mpart.
 * Our bitmap-root coordinates share the recovered constant translation. */
static s16 PsxHeight(u8 i){return PSX_GLOBAL_GROUND_Y-PsxHurt(i,128).top;}
static u8 PsxOverlap(PsxBox a,PsxBox b){return !(a.left>b.right||a.top>b.bottom||a.right<b.left||a.bottom<b.top);}
_Static_assert(sizeof(PsxStrike)==10,"Native strike record ABI");
static void PsxNormalStrike(u8 i,PsxStrike *s){Read(mk_action[i]==ACT_EXTRA?PSX_KANO_SWIPE_STRIKE:PSX_NORMAL_STRIKES+((u16)PsxOwnSlot(i)*12+PsxNormalStrikeKind(i))*10,s,10);}
static u8 PsxStrikeBox(u8 i,const PsxStrike *s,s16 x,s16 y,u8 face){
    mk_attack_root[i][0]=x;mk_attack_root[i][1]=y;
    PsxBox attack={x+s->left[face],y+s->top,0,0};
    attack.right=attack.left+s->width;attack.bottom=attack.top+s->height;
    mk_attack_box[i]=attack;
    __asm__ __volatile__("" ::: "memory");
    return !PsxNoCol(1-i)&&PsxOverlap(attack,PsxHurt(1-i,s->flags));
}
/* Twelve ephemeral strike bytes after both projectile histories. Loading
 * borrows the whole sector; no pointer survives that transition. Rendering
 * and interrupts do not touch this tail during a foreground process visit. */
#define mk_strike_scratch (bounds+PROJECTILE_HISTORY_OFFSET+2*SHOT_DRAW_SLOTS*5)
_Static_assert(PROJECTILE_HISTORY_OFFSET+2*SHOT_DRAW_SLOTS*5+sizeof(PsxExtendedStrike)<=sizeof(bounds),"Strike scratch exceeds inactive sector tail");
static const PsxExtendedStrike *PsxExtendedAt(u8 kind){
    Read(PSX_EXTENDED_STRIKES+(u16)kind*12,mk_strike_scratch,12);return (PsxExtendedStrike *)(mk_strike_scratch);
}
static const PsxExtendedStrike *PsxComboStrike(u8 i){return PsxExtendedAt(PSX_COMBO_STRIKE_BASE+PsxComboAt(i,mk_combo_node[i])->strike);}
static const PsxExtendedStrike *PsxExtendedRule(u8 i,u8 action,u8 shot){
    u8 sonya=PsxPairedAction(i);
    if(!shot&&sonya>=13){Read(sonya==15?PSX_LIU_BIKE_STRIKE:sonya==13?PSX_BIKE_STRIKE:PsxOwnAddress(PsxOwnSlot(i),PSX_OWN_PAIRED)+PSX_PAIRED_STRIKE,mk_strike_scratch,12);return (PsxExtendedStrike *)(mk_strike_scratch);}
    u8 kind=shot?(action==32+16?4:5):action==ACT_RUSH?4:action==ACT_AIR_PUNCH?0:1; /* Cyrax's rush row is his bomb blast. */
    if(kind<2&&jump_dx[i])kind+=2;
    return PsxExtendedAt(shot&&mk_projectile[i]==5?PSX_SKY_STRIKE:PsxOwnSlot(i)*6+kind);
}
SIZE_TUNED("no-split-wide-types") static u8 PsxBodyCollision(u8 i){
    /* Keep the normal timing rule intact while testing strike geometry. */
    const PsxStrike *rule;
    if(PsxNormalKind(i)<13){rule=(PsxStrike *)(mk_strike_scratch);PsxNormalStrike(i,(PsxStrike *)rule);}
    else rule=mk_action[i]==ACT_COMBO?&PsxComboStrike(i)->box:
        &PsxExtendedRule(i,mk_action[i],0)->box;
    return PsxStrikeBox(i,rule,PsxRootX(i),PsxRootY(i),attack_facing[i]);
}
static void ShotImpact(u8 i);
static u8 PsxProjectileCollision(u8 i){
    u8 kind=mk_projectile[i],face=mk_projectile_flip[i];
    if(kind==16||(kind==18&&mk_reaction[1-i]==62))return 0; /* The bomb strikes only when it explodes; the rope only pulls. */
    if(kind==5){
        if(mk_projectile_age[i]<10||sky_break[i])return 0;
        if(PsxStrikeBox(i,&PsxExtendedRule(i,ACT_SHOT,1)->box,mk_projectile_x[i],mk_projectile_y[i],face)){
            sky_break[i]=129;return 1;
        }
        if(mk_projectile_y[i]>=-160){mk_projectile_y[i]=-160;sky_break[i]=1;}
        return 0;
    }
    if(kind==7&&mk_clone[i].death){
        /* rocket_explode: the homing rocket strikes once, where it ends. */
        if(mk_clone[i].death<2)return 0;
        u8 hit=PsxStrikeBox(i,&PsxExtendedRule(i,ACT_SHOT,1)->box,mk_projectile_x[i],mk_projectile_y[i],face);
        if(!hit){mk_projectile[i]=0;ShotImpact(i);}
        return hit;
    }
    if(mk_projectile_age[i]<2){
        if(kind!=2&&kind!=4)return 0;
        Read(PSX_PREFLIGHT_STRIKES+(kind==4?10:0),mk_strike_scratch,10);
        return PsxStrikeBox(i,(PsxStrike *)(mk_strike_scratch),mk_projectile_x[i],mk_projectile_y[i],face);
    }
    s16 left;Read(ShotRoot(kind-1)+(u16)ShotPhase(i)*11+9,&left,2);
    s16 edge=mk_projectile_x[i]+(face?-left:left);
    if((face&&edge<=(s16)(mk_camera>>16))||(!face&&edge>(s16)(mk_camera>>16)+319)){
        mk_projectile[i]=0;return 0;
    }
    return PsxStrikeBox(i,&PsxExtendedRule(i,ACT_SHOT,1)->box,mk_projectile_x[i],mk_projectile_y[i],face);
}
static void PsxPropRead(u8 i);
static u8 PsxCastCollision(u8 i){
    if(mk_action[i]!=ACT_SHOT||PsxSkyCast(i))return 0;
    u8 sub=FighterHas(i,FT_CLONE),age=mk_action_tick[i],n;
    if(sub){if(age<9||age>21||(age-9)%3)return 0;n=(age-9)/3;}
    else{
        u8 start=PsxAirCast(i)?8:PsxLowCast(i)?12:16;
        if(!FighterHas(i,FT_DRAGON)||age<start||age>start+12||(age-start)%4)return 0;n=5+(age-start)/4;
    }
    u8 check[4];Read(PSX_CAST_CHECKS+(u16)n*4,check,4);
    u8 x=check[0],y=check[1],w=check[2],h=check[3];
    s16 root=sub?PsxRootX(i):mk_cast_x[i],top=sub?PsxRootY(i):mk_cast_y[i];
    PsxBox b={root+(attack_facing[i]?-(s16)x:(s16)x-w),top+y,0,0};
    b.right=b.left+w;b.bottom=b.top+h;
    mk_attack_root[i][0]=root;mk_attack_root[i][1]=top;mk_attack_box[i]=b;
    if(PsxNoCol(1-i)||!PsxOverlap(b,PsxHurt(1-i,PsxExtendedRule(i,ACT_SHOT,1)->box.flags))){
        /* lk_prezap matches and advances the next slave, then sleeps four
           fields. Its collision uses the preceding match, not this one. */
        if(!sub&&age<PsxCastRelease(i))PsxCastSlave(i);
        return 0;
    }
    /* The source returns straight into sz_post_zap / lkzap5 on contact. */
    mk_action_tick[i]=PsxCastRelease(i);
    if(PsxAirCast(i))PsxPropRead(i);
    if(age==mk_action_tick[i])mk_projectile[i]=0; /* Only this wake's newly released shot. */
    return 1;
}
