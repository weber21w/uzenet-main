#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "../rules.h"
typedef char size_check[sizeof(CGame)==128?1:-1];
int main(void){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
    uint8_t in[135],out[138];while(fread(in,1,135,stdin)==135){CGame g;memcpy(&g,in+1,128);uint8_t *a=in+129;uint16_t seed=a[1]|((uint16_t)a[2]<<8);memset(out,0,138);
        if(in[0]==0)cInit(&g,&seed);
        if(in[0]==1)out[128]=cCount(a,a[4],a[5],out+131);
        if(in[0]==2)out[128]=cDiscard(&g,a[0],a[1],a[2]);
        if(in[0]==3)out[128]=cPlay(&g,a[0],a[1]);
        if(in[0]==4)out[128]=cNext(&g,&seed);
        if(in[0]==8)out[128]=cGo(&g,a[0]);
        if(in[0]==9)out[128]=cBotDiscard(&g,a[0],a[1],out+129);
        if(in[0]==10)out[128]=cBotPeg(&g,a[0],out+129);
        if(in[0]==11)cPegPoints(g.seq,g.seqN,g.total,out+131);
        if(in[0]==12){CThink w={0};while(!cThinkStep(&g,a[0],a[1],&w,out+129)){}out[128]=1;}
        memcpy(out,&g,128);out[136]=seed;out[137]=seed>>8;fwrite(out,1,138,stdout);
    }return 0;
}
