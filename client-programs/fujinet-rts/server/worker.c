/* Native server process: one authoritative game, no shell or network access. */
#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "../shared/online_engine.h"
int main(void){NGame g;uint8_t in[12],out[16561],ok;
#ifdef _WIN32
_setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
nInit(&g,1);
while(fread(in,1,12,stdin)==12){ok=1;
switch(in[0]){
case 0:nInit(&g,rWord(in+1));break;
case 1:g.humans=in[1]&3;g.bots=in[2]&3;break;
case 2:if(g.phase==0)g.phase=1;else ok=0;break;
case 3:ok=nOrder(&g,in[1],in[2],in[3],in[4],in[5]);break;
case 4:nStep(&g);break;
case 5:g.phase=3;break;
case 6:break;
default:ok=0;break;
}
out[0]=ok;nSnapshot(&g,out+1);memcpy(out+177,g.world,16384);if(fwrite(out,1,16561,stdout)!=16561)return 1;fflush(stdout);
}return 0;}
