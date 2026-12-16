#include <assert.h>
#include <stdio.h>
#define POOL_FAST_VISUALS 1
#include "../uze_billiards.c"

int main(void){
    const s16 spins[][3]={{0,-30,0},{12,20,10},{-40,0,0},{0,0,54},{130,90,20}};
    const u8 rates[]={22,24,30,60};
    for(u8 ri=0;ri<4;ri++)for(u8 j=0;j<5;j++){
        u8 rate=rates[ri];
        Ball b;Billiards_InitBall(&b,40,40,0,0,spins[j][0],spins[j][1],spins[j][2]);
        BilliardsParams p={.dt=FX_ONE/rate};fix x=FX_ONE,y=0,z=0;
        fix limit=FX_FROM_INT(p.dt>2731?40:(p.dt>2185?44:(p.dt>1093?55:70)));
        u8 high=FX_ABS(b.wx)+FX_ABS(b.wy)+FX_ABS(b.wz)>limit;
        for(u8 frame=1;frame<=200;frame++){
            if(!high){
            fix dx=FX_MUL(b.wx,p.dt),dy=FX_MUL(b.wy,p.dt),dz=FX_MUL(b.wz,p.dt);
            fix t2=FX_MUL(dx,dx)+FX_MUL(dy,dy)+FX_MUL(dz,dz),t4=FX_MUL(t2,t2);
            rotate_unit_vector_step(&x,&y,&z,dx,dy,dz,FX_ONE-t2/6+t4/120,(FX_ONE>>1)-t2/24+t4/720);
            if(!(frame&7))norm3_fx(&x,&y,&z);
            }
            advance_orientation(&b,&p);
            assert(b.wx==FX_FROM_INT(spins[j][0]) && b.wy==FX_FROM_INT(spins[j][1]) && b.wz==FX_FROM_INT(spins[j][2]));
            if(!high){
            assert(FX_ABS(b.nx-x)<FX_ONE/20);
            assert(FX_ABS(b.ny-y)<FX_ONE/20);
            assert(FX_ABS(b.nz-z)<FX_ONE/20);
            }else{
                double nx=b.nx/65536.,ny=b.ny/65536.,nz=b.nz/65536.;
                assert(nx*nx+ny*ny+nz*nz>0.90 && nx*nx+ny*ny+nz*nz<1.10);
            }
        }
    }
    puts("Texture rotation: ordinary-spin fidelity, bounded high-speed animation, unchanged physical spin: PASS");
    return 0;
}
