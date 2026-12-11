#include <stdio.h>
#include "../bots.h"
int main(void){unsigned p,level,seed,v;uint8_t b[121],last[2],out[121],candidate[121],q[121],parent[121];while(scanf("%u %u %u",&p,&level,&seed)==3){for(int i=0;i<2;i++){if(scanf("%u",&v)!=1)return 2;last[i]=v;}for(int i=0;i<121;i++){if(scanf("%u",&v)!=1)return 2;b[i]=v;}uint16_t rng=seed;uint8_t n=ccBotChoose(b,p,level,&rng,last,out,candidate,q,parent);printf("%u %u",rng,n);for(int i=0;i<n;i++)printf(" %u",out[i]);puts("");}return 0;}
