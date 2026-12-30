/* Lossless arcade collision masks. Foreground only; no persistent SRAM.
 * Mask cells are four arcade pixels. Project scaled actor coordinates back
 * to that grid before applying the arcade's round-to-nearest-cell rule. */
#include "primalrage_collision_assets.h"
typedef struct {
    __uint24 address; /* Physical SPI address only; world X/Y are unchanged. */
    int16_t x,y;
    uint8_t first,last,flip,rect[4],row[8];
} PrimalCollider;
typedef char PrimalCollisionScratchFits[2*sizeof(PrimalCollider)+sizeof(NormalShape)<=COMBAT_GRAB_OFFSET?1:-1];
#define primal_collider ((PrimalCollider *)(walk_cache+COMBAT_SHAPE_OFFSET))
static uint8_t PrimalColliderLoad(uint8_t i,uint8_t attack){
    PrimalCollider *c=&primal_collider[attack?0:1];
    NormalShape *shape=(NormalShape *)(walk_cache+2*sizeof(PrimalCollider));
    FighterShape(i,shape);
    if(!(shape->mask&(attack?8:7)))return 0;
    memcpy(c->rect,&shape->boxes[attack?3:0],4);
    SuperFrame frame=SequenceCurrent(i);
    uint16_t pose=PrimalPoseIndex(i,frame.pose,frame.flags);
    AudioRead(PRIMAL_MASK_DIRECTORY+(uint32_t)pose*8,c->row,8);
    c->address=PRIMAL_MASK_BASE+(i?PRIMAL_MASK_BANK_BYTES:0)+(uint32_t)c->row[0]+((uint32_t)c->row[1]<<8)+((uint32_t)c->row[2]<<16);
    c->first=c->row[5];c->last=c->row[6];c->flip=GAME_SLOT(game.fighter,i).face;
    int16_t origin=c->flip?c->row[3]:256-c->row[3];
    origin+=c->flip?-(int8_t)c->row[7]:(int8_t)c->row[7]; /* Supplied body-center X, beside the collision origin. */
    c->x=(5*GAME_SLOT(game.fighter,i).x+(int16_t)(GAME_SLOT(game.air,i).fraction>>5)-2*origin+4)>>3;
    c->y=(14400L-PrimalRootY(i)-64*(int16_t)c->row[4])>>8;
    if(c->flip)c->rect[0]=64-c->rect[0]-c->rect[2];
    if(c->first==c->last||!c->rect[2]||!c->rect[3])return 0;
    return 1;
}
PRIMAL_PHASE_OPT static uint8_t PrimalConnect(uint8_t i,uint8_t shot){
    PrimalCollider *a=&primal_collider[0],*b=&primal_collider[1];
    if(!shot&&!PrimalColliderLoad(i,1))return 0;
    if(!PrimalColliderLoad(i^1,0))return 0;
    if(shot){
        /* Arcade $24392/$24548: solid 4x4-cell projectile against body mask.
         * Diablo's child-object X correction is ROM $663d0 + 5*4 = 20. */
        Projectile *p=&GAME_SLOT(game.projectile,i);
        uint16_t profile=SequenceShotWord(i,game.shot_strength[i],23),count=SequenceShotWord(i,game.shot_strength[i],25);
        uint8_t active;SequenceRead(i,profile+(count-1-PrimalShotRemaining(i))*8+7,&active,1);if(!active)return 0;
        a->address=0;a->x=(5*(p->x-16)+4)>>3;
        a->y=(446-5*(int16_t)(int8_t)(shot_y[i]>>8)+4)>>3;a->first=0;a->last=4;a->flip=0;
        a->rect[0]=a->rect[1]=0;a->rect[2]=64;a->rect[3]=4;
        /* Native projectile service adds hurt-region offsets to the origin,
         * then indexes the unshifted body bitmap with a fixed 48-row span. */
        b->x+=b->rect[0];b->y+=b->rect[1];
        b->rect[0]=b->rect[1]=0;b->rect[3]=48;
    }
    int16_t left=a->x+a->rect[0],right=left+a->rect[2];
    int16_t edge=b->x+b->rect[0];
    if(left<edge)left=edge;
    edge+=b->rect[2];if(right>edge)right=edge;
    /* ROM $65f54/$6605c index zero is all ones, including when a clipped
     * attack ends exactly at column 32. Preserve that native mask edge. */
    if(right<left)return 0;
    if(right==left){
        if(a->x+a->rect[0]!=edge||((left-a->x)!=0&&(left-a->x)!=32))return 0;
        right=left+32;
    }else if(right-a->x==32)right=a->x+64;
    if(right>b->x+64)right=b->x+64;
    if(right<=left)return 0;
    int16_t top=a->y+a->rect[1],bottom=top+a->rect[3];
    edge=b->y+b->rect[1];if(top<edge)top=edge;
    edge+=b->rect[3];if(bottom>edge)bottom=edge;
    edge=a->y+a->first;if(top<edge)top=edge;
    edge=b->y+b->first;if(top<edge)top=edge;
    edge=a->y+a->last;if(bottom>edge)bottom=edge;
    edge=b->y+b->last;if(bottom>edge)bottom=edge;
    for(int16_t y=top;y<bottom;y++){
        PRIMAL_AUDIO_SERVICE();
        if(shot){memset(a->row,0,8);a->row[0]=15;}
        else AudioRead(a->address+(uint16_t)(y-a->y-a->first)*8,a->row,8);
        AudioRead(b->address+(uint16_t)(y-b->y-b->first)*8,b->row,8);
        for(int16_t x=left;x<right;x++){
            uint8_t ax=x-a->x,bx=x-b->x;
            if(a->flip)ax=63-ax;if(b->flip)bx=63-bx;
            if((a->row[ax>>3]&(1<<(ax&7)))&&(b->row[bx>>3]&(1<<(bx&7))))return 1;
        }
    }
    return 0;
}
#undef primal_collider
