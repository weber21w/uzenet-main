/* Original ROM blood shapes, clipped and restored with the SFA2 compositor. */
#include "blood_assets.h"
typedef struct __attribute__((packed)) {u8 age[2],heavy[2],flip[2];s16 x[2];s8 y[2];} BloodState;
_Static_assert(sizeof(BloodState)==12,"Blood snapshot/debugger alias layout");
BloodState blood_state __asm__("mk_blood_state") __attribute__((externally_visible));
static BloodState blood_scene;
#define mk_blood_age blood_state.age
#define mk_blood_heavy blood_state.heavy
#define mk_blood_flip blood_state.flip
#define mk_blood_x blood_state.x
#define mk_blood_y blood_state.y
#define draw_blood_age blood_scene.age
#define draw_blood_heavy blood_scene.heavy
#define draw_blood_flip blood_scene.flip
#define draw_blood_x blood_scene.x
#define draw_blood_y blood_scene.y
static s16 blood_old_x[2][2];
static s8 blood_old_y[2][2];
static u8 blood_old_active[2][2];
static void BloodReset(void){memset((void *)mk_blood_age,0,2);}
SIZE_TUNED("no-tree-ter") static void BloodHit(u8 target,u8 flip,u8 heavy,u8 low){
    mk_blood_age[target]=1;mk_blood_heavy[target]=heavy;mk_blood_flip[target]=flip;
    /* Keep world X intact; bounds/blitting align after subtracting camera. */
    mk_blood_x[target]=mk_x[target];
    mk_blood_y[target]=(low?62:36)-(mk_launch_height[target]?mk_launch_height[target]:mk_jump_height[target]);
}
static void BloodStep(void){
    for(u8 i=0;i<2;i++)if(mk_blood_age[i]){
        if(++mk_blood_age[i]>MK_BLOOD_FRAMES*4)mk_blood_age[i]=0;
    }
}
static void BloodPrepare(void){memcpy(&blood_scene,&blood_state,sizeof blood_scene);}
/* Columns of the 48-wide spray picture that hold paint: light, heavy, and
   the same two mirrored. */
#define blood_spans ((const u8 (*)[2])(runtime_rules+MK_RULE_BLOOD_SPANS))
static void BloodBounds(u8 *lo,u8 *hi){
    for(u8 i=0;i<2;i++)for(u8 old=0;old<2;old++){
        if(!(old?blood_old_active[back-61][i]:draw_blood_age[i]))continue;
        s16 x=ScreenX(old?blood_old_x[back-61][i]:draw_blood_x[i])&~1;
        s8 y=old?blood_old_y[back-61][i]:draw_blood_y[i];
        u8 flags=old?blood_old_active[back-61][i]:1|(draw_blood_heavy[i]<<1)|(draw_blood_flip[i]<<2);
        u8 heavy=flags&2,flip=flags&4;
        if((s16)line<y||(s16)line>=y+(heavy?62:43))continue;
        const u8 *span=blood_spans[(flip?2:0)+(heavy?1:0)];
        s16 l=x+span[0],r=x+span[1];if(l<0)l=0;if(r>160)r=160;
        if(l<*lo)*lo=l;if(r>*hi)*hi=r;
    }
}
/* The screen nibbles a 2-bit spray pair covers; a mirrored spray swaps them. */
#define blood_nibbles ((const u8 (*)[4])(runtime_rules+MK_RULE_BLOOD_NIBBLES))
static __attribute__((noinline)) void BloodBlit(u8 lo,u8 hi){
    for(u8 i=0;i<2;i++)if(draw_blood_age[i]){
        s16 y=(s16)line-draw_blood_y[i];if(y<0||y>=(draw_blood_heavy[i]?62:43))continue;
        u8 bits[6];u32 a=pgm_read_dword(&mk_blood_offsets[draw_blood_heavy[i]])+(u16)((draw_blood_age[i]-1)/4)*384+(u16)y*6;
        Read(a,bits,6);
        s16 screen=ScreenX(draw_blood_x[i])&~1;s16 l=lo-screen,r=hi-screen;
        const u8 *span=blood_spans[(draw_blood_flip[i]?2:0)+draw_blood_heavy[i]];
        u8 left=span[0],right=span[1];
        if(l<left)l=left;if(r>right)r=right;
        if(!(bits[0]|bits[1]|bits[2]|bits[3]|bits[4]|bits[5]))continue;
        u8 *dst=row+(screen+l-lo)/2,ink=FighterByte(i,FIGHTER(blood)),flip=!!draw_blood_flip[i];
        for(u8 p=l;p<r;p+=2){
            u8 src=flip?46-p:p;
            u8 mask=(bits[src>>3]>>(6-(src&7)))&3;
            u8 m=blood_nibbles[flip][mask];
            *dst=(*dst&~m)|(ink&m);
            dst++;
        }
    }
}
static void BloodPresent(void){
    for(u8 i=0;i<2;i++){
        blood_old_x[back-61][i]=draw_blood_x[i];blood_old_y[back-61][i]=draw_blood_y[i];
        blood_old_active[back-61][i]=draw_blood_age[i]?(1|(draw_blood_heavy[i]<<1)|(draw_blood_flip[i]<<2)):0;
    }
}
