#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "../rules.h"
typedef char size_check[sizeof(MGame)==36?1:-1];
int main(void){
#ifdef _WIN32
_setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
uint8_t in[43],out[42];MHistory h;memset(&h,0,sizeof(h));while(fread(in,1,sizeof(in),stdin)==sizeof(in)){MGame g;memcpy(&g,in+1,36);uint8_t result=0,args[3]={0};uint16_t seed=in[41]|((uint16_t)in[42]<<8);
switch(in[0]){case 0:mInit(&g);h.n=0;mRecord(&g,&h);result=1;break;case 1:result=mLegal(&g,in[37],in[38],in[39]);break;case 2:result=mDo(&g,in[37],in[38],in[39]);if(result)mRecord(&g,&h);break;case 3:result=mBot(&g,in[40],&seed,args);break;case 4:mRecord(&g,&h);result=1;break;}
memcpy(out,&g,36);out[36]=result;memcpy(out+37,args,3);out[40]=seed;out[41]=seed>>8;if(fwrite(out,1,sizeof(out),stdout)!=sizeof(out))return 1;fflush(stdout);}return 0;}
