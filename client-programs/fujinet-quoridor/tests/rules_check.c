#include <stdio.h>
#include "../rules.h"
int main(void){unsigned op,a,b,c,v;QGame g;QWork w;while(scanf("%u %u %u %u",&op,&a,&b,&c)==4){uint8_t *data=(uint8_t *)&g;for(unsigned i=0;i<sizeof(g);i++){if(scanf("%u",&v)!=1)return 2;data[i]=v;}
    if(op==0){uint8_t moves[12],n=qMoves(&g,a,moves);printf("%u",n);for(unsigned i=0;i<n;i++)printf(" %u",moves[i]);for(unsigned p=0;p<4;p++)printf(" %u",g.mask&(1<<p)?qDistance(&g,g.pawn[p],p,&w):0);puts("");}
    else if(op==1)printf("%u\n",qWallLegal(&g,g.turn,a,b,c,&w,0));
    else{uint8_t ok=op==2?qMove(&g,a):op==3?qWall(&g,a,b,c,&w):qPass(&g,&w);printf("%u",ok);for(unsigned i=0;i<sizeof(g);i++)printf(" %u",data[i]);puts("");}
}return 0;}
