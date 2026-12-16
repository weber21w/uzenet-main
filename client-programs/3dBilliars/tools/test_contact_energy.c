#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../uze_billiards.c"

/* Scale kinetic energy by 10/m: 5*v^2 + 2*R^2*w^2 for a solid sphere.
 * Keep raw Q32 products so the check is independent of game FX_MUL. */
static int64_t kinetic(const Ball *b){
    int64_t vx=b->vx,vy=b->vy,vz=(int64_t)b->vz_q8*256;
    int64_t wx=b->wx,wy=b->wy,wz=b->wz;
    return 5*(vx*vx+vy*vy+vz*vz)+2*BALL_RADIUS*BALL_RADIUS*(wx*wx+wy*wy+wz*wz);
}
static BilliardsParams params={.dt=(fix)((1L<<16)/22),.g=FX_FROM_INT(420),
    .e_ball=FX_ONE-(FX_ONE>>6),.e_rail=FX_ONE-(FX_ONE>>4)};
static void init(Ball *b){Billiards_InitBall(b,40,40,0,0,0,0,0);b->kind=BALL_SOLID;}
int main(void){
    unsigned pairs=0,rails=0,jaws=0;
    const fix normals[][2]={{FX_ONE,0},{0,FX_ONE},{-FX_ONE,0},{0,-FX_ONE},
        {39322,52429},{-39322,52429},{39322,-52429},{-39322,-52429},
        {52429,39322},{-52429,39322},{52429,-39322},{-52429,-39322}};
    for(unsigned n=0;n<sizeof normals/sizeof normals[0];n++){
        fix nx=normals[n][0],ny=normals[n][1],tx=-ny,ty=nx;
        for(int sa=-24;sa<=24;sa+=6)for(int sb=-24;sb<=24;sb+=6)
        for(int tangent=-90;tangent<=90;tangent+=30){
            Ball b[2];init(b);init(b+1);
            b[1].x=b[0].x+FX_MUL(FX_FROM_INT(7),nx);
            b[1].y=b[0].y+FX_MUL(FX_FROM_INT(7),ny);
            b[0].vx=FX_MUL(FX_FROM_INT(80),nx)+FX_MUL(FX_FROM_INT(tangent),tx);
            b[0].vy=FX_MUL(FX_FROM_INT(80),ny)+FX_MUL(FX_FROM_INT(tangent),ty);
            b[1].vx=FX_MUL(-FX_FROM_INT(20),nx);b[1].vy=FX_MUL(-FX_FROM_INT(20),ny);
            b[0].wz=FX_FROM_INT(sa);b[1].wz=FX_FROM_INT(sb);
            fix mx=b[0].vx+b[1].vx,my=b[0].vy+b[1].vy;
            int64_t before=kinetic(b)+kinetic(b+1);
            collide_ball_ball(b,b+1,&params);
            assert(b[0].vx+b[1].vx==mx && b[0].vy+b[1].vy==my);
            assert(kinetic(b)+kinetic(b+1)<=before+before/1000000+(INT64_C(1)<<28));
            pairs++;
        }
        for(int spin=-24;spin<=24;spin+=6)for(int tangent=-90;tangent<=90;tangent+=30)
        for(int direction=-1;direction<=1;direction+=2){
            Ball b;init(&b);b.vx=FX_MUL(FX_FROM_INT(60*direction),nx)+FX_MUL(FX_FROM_INT(tangent),tx);
            b.vy=FX_MUL(FX_FROM_INT(60*direction),ny)+FX_MUL(FX_FROM_INT(tangent),ty);b.wz=FX_FROM_INT(spin);
            Ball old=b;int64_t before=kinetic(&b);
            reflect_velocity(&b,nx,ny,FX_ONE-(FX_ONE>>3),FX_ONE>>4);
            assert(kinetic(&b)<=before+before/1000000+(INT64_C(1)<<28));
            if(direction>0)assert(b.vx==old.vx && b.vy==old.vy && b.wz==old.wz);
            jaws++;
            if(n<4){
                b=old;collide_rail(&b,nx,ny,&params);
                assert(kinetic(&b)<=before+before/1000000+(INT64_C(1)<<28));
                if(direction>0)assert(b.vx==old.vx && b.vy==old.vy && b.wz==old.wz);
                rails++;
            }
        }
    }
    printf("Glancing/spin contacts: %u ball pairs conserve momentum; %u jaws and %u rails respect approach direction and kinetic-energy bounds: PASS\n",pairs,jaws,rails);
}
