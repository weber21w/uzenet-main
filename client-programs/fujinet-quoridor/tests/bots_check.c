#include <stdio.h>
#include "../rules.h"
int main(void){unsigned level,seed,last,v;QGame g;QWork w;while(scanf("%u %u %u",&level,&seed,&last)==3){uint8_t *data=(uint8_t *)&g;for(unsigned i=0;i<sizeof(g);i++){if(scanf("%u",&v)!=1)return 2;data[i]=v;}uint16_t rng=seed;uint8_t args[3];unsigned op=qBot(&g,level,&rng,last,&w,args);printf("%u %u %u %u %u\n",rng,op,args[0],args[1],args[2]);}return 0;}
