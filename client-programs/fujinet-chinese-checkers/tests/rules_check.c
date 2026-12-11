#include <stdio.h>
#include "../rules.h"
int main(void){unsigned p,n,v;uint8_t b[121],path[121];while(scanf("%u %u",&p,&n)==2){for(int i=0;i<121;i++){if(scanf("%u",&v)!=1)return 2;b[i]=v;}for(unsigned i=0;i<n;i++){if(scanf("%u",&v)!=1)return 2;path[i]=v;}printf("%u\n",pathLegal(b,p,path,n));}return 0;}
