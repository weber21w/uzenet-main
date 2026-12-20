#include <stdio.h>
#include "../uze_billiards.h"

static const BilliardsParams P={
    .dt=(fix)((1L<<16)/60),
    .g=FX_FROM_INT(420),
    .mu_slide=FX_ONE>>2,
    .mu_roll=FX_ONE>>7,
    .e_ball=FX_ONE-(FX_ONE>>6),
    .e_rail=FX_ONE-(FX_ONE>>4),
    .magnus_k=FX_FROM_INT(2)
};

static void prepare(Ball* b, s16 x, s16 y, s16 vx){
    Billiards_InitBall(b,x,y,vx,0,0,0,0);
    b->kind=BALL_SOLID;
    b->id=0;
}

int main(void){
    Ball b[2];

    prepare(&b[0],40,40,20);
    b[1]=b[0]; b[1].pocketed=1; b[1].active=0;
    Billiards_Step(b,2,&P);
    if(_uze_last_physics_substeps!=1){
        fprintf(stderr,"low-speed step count failed: %u\n",_uze_last_physics_substeps);
        return 1;
    }

    prepare(&b[0],40,40,220);
    prepare(&b[1],49,40,-220);
    b[0].id=0; b[1].id=1;
    Billiards_Step(b,2,&P);
    if(_uze_last_physics_substeps!=2){
        fprintf(stderr,"high-speed step count failed: %u\n",_uze_last_physics_substeps);
        return 2;
    }
    if(b[0].vx>=0 || b[1].vx<=0 || b[0].x>=b[1].x){
        fprintf(stderr,"high-speed collision failed: vx=%ld,%ld x=%ld,%ld\n",
            (long)b[0].vx,(long)b[1].vx,(long)b[0].x,(long)b[1].x);
        return 3;
    }

    prepare(&b[0],40,40,220);
    b[0].wz=FX_FROM_INT(5);
    b[0].masse_strength=64;
    b[0].masse_t=10;
    b[1]=b[0]; b[1].pocketed=1; b[1].active=0;
    Billiards_Step(b,2,&P);
    if(_uze_last_physics_substeps!=2 || b[0].masse_t!=9){
        fprintf(stderr,"masse frame decay failed: steps=%u t=%u\n",
            _uze_last_physics_substeps,b[0].masse_t);
        return 4;
    }

    puts("iteration18 adaptive substeps: PASS");
    return 0;
}
