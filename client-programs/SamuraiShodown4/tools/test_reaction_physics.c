#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "reaction_physics.h"
int main(void){
    FILE *f=fopen("build/recovered-combat/reactions/physics-vectors.txt","r");
    assert(f);unsigned long x,y,ex,ey;int vx,vy,ax,ay,evx,evy;unsigned count=0;
    while(fscanf(f,"%lu %lu %d %d %d %d %lu %lu %d %d",&x,&y,&vx,&vy,&ax,&ay,&ex,&ey,&evx,&evy)==10){
        ReactionPhysics r={(uint32_t)x,(uint32_t)y,vx,vy,ax,ay};
        ReactionAdvance(&r);
        assert(r.x==ex&&r.y==ey&&r.vx==evx&&r.vy==evy);count++;
    }
    assert(feof(f)&&count);fclose(f);
    /* Explicit fractional carry/borrow and signed velocity wrap boundaries. */
    ReactionPhysics r={0,0,-1,1,-32768,32767};ReactionAdvance(&r);
    assert(r.x==0xffffff&&r.y==0xffffff&&r.vx==32767&&r.vy==-32768);
    printf("Reaction physics: %u source/mirrored vectors and wrap boundaries passed\n",count);
    return 0;
}
