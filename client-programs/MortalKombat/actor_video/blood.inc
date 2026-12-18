/* Original ROM blood shapes, clipped and restored with the SFA2 compositor. */
#include "blood_assets.h"
MK_STATE u8 mk_blood_age[2],mk_blood_heavy[2],mk_blood_flip[2];
MK_STATE s16 mk_blood_x[2];
MK_STATE s8 mk_blood_y[2];
static s16 blood_old_x[2][2];
static s8 blood_old_y[2][2];
static u8 blood_old_active[2][2];
static u8 blood_damage;
static void BloodReset(void){memset((void *)mk_blood_age,0,2);}
static void BloodHit(u8 target,u8 flip,u8 heavy,u8 low){
    mk_blood_age[target]=1;mk_blood_heavy[target]=heavy;mk_blood_flip[target]=flip;
    mk_blood_x[target]=mk_x[target]&~1;
    mk_blood_y[target]=(low?62:36)-mk_jump_height[target];
}
static void BloodStep(void){
    for(u8 i=0;i<2;i++)if(mk_blood_age[i]){
        if(++mk_blood_age[i]>MK_BLOOD_FRAMES*4)mk_blood_age[i]=0;
    }
}
static void BloodBounds(u8 *lo,u8 *hi){
    if(!blood_damage)return;
    for(u8 i=0;i<2;i++)for(u8 old=0;old<2;old++){
        if(!(old?blood_old_active[back-61][i]:mk_blood_age[i]))continue;
        s16 x=old?blood_old_x[back-61][i]+scroll_delta:mk_blood_x[i];
        s8 y=old?blood_old_y[back-61][i]:mk_blood_y[i];
        u8 flags=old?blood_old_active[back-61][i]:1|(mk_blood_heavy[i]<<1)|(mk_blood_flip[i]<<2);
        u8 heavy=flags&2,flip=flags&4;
        if((s16)line<y||(s16)line>=y+(heavy?62:43))continue;
        s16 l=x+(flip?6:heavy?0:24),r=x+(flip?(heavy?48:24):42);
        Damage(lo,hi,l,r);
    }
}
static void __attribute__((noinline)) BloodBlit(u8 lo,u8 hi){
    for(u8 i=0;i<2;i++)if(mk_blood_age[i]){
        s16 y=(s16)line-mk_blood_y[i];if(y<0||y>=(mk_blood_heavy[i]?62:43))continue;
        u8 bits[6];u32 a=pgm_read_dword(&mk_blood_offsets[mk_blood_heavy[i]])+(u16)((mk_blood_age[i]-1)/4)*384+(u16)y*6;
        Read(a,bits,6);
        s16 l=lo-mk_blood_x[i],r=hi-mk_blood_x[i];
        u8 left=mk_blood_flip[i]?6:mk_blood_heavy[i]?0:24,right=mk_blood_flip[i]?(mk_blood_heavy[i]?48:24):42;
        if(l<left)l=left;if(r>right)r=right;
        if(!(bits[0]|bits[1]|bits[2]|bits[3]|bits[4]|bits[5]))continue;
        u8 *dst=row+(mk_blood_x[i]+l-lo)/2;
        for(u8 p=l;p<r;p+=2){
            u8 src=mk_blood_flip[i]?46-p:p;
            u8 mask=(bits[src>>3]>>(6-(src&7)))&3;
            if(mk_blood_flip[i])mask=((mask&1)<<1)|(mask>>1);
            if(mask&2)*dst&=0x0f;
            if(mask&1)*dst&=0xf0;
            dst++;
        }
    }
}
static void BloodPresent(void){
    for(u8 i=0;i<2;i++){
        blood_old_x[back-61][i]=mk_blood_x[i];blood_old_y[back-61][i]=mk_blood_y[i];
        blood_old_active[back-61][i]=mk_blood_age[i]?(1|(mk_blood_heavy[i]<<1)|(mk_blood_flip[i]<<2)):0;
    }
}
