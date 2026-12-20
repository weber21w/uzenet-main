#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "../rules.h"
typedef char size_check[sizeof(PGame)==262?1:-1];
int main(void){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
    uint8_t in[266],out[266];while(fread(in,1,266,stdin)==266){PGame g;memcpy(&g,in+1,262);uint8_t *a=in+263;uint16_t seed=a[1]|((uint16_t)a[2]<<8);memset(out,0,266);
        if(in[0]==0)pInit(&g,&seed);if(in[0]==1)out[262]=pLegal(&g,a[0],a[1]);if(in[0]==2)out[262]=pBid(&g,a[0],a[1]);if(in[0]==3)out[262]=pPlay(&g,a[0],a[1]);if(in[0]==4)out[262]=pNext(&g,&seed);if(in[0]==6)pScore(&g);if(in[0]==9)out[263]=pBotBid(&g,a[0],a[1]);if(in[0]==10)out[263]=pBotPlay(&g,a[0]);memcpy(out,&g,262);out[264]=seed;out[265]=seed>>8;fwrite(out,1,266,stdout);
    }return 0;
}
