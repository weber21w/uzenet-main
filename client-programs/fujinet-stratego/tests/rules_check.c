#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "../rules.h"
int main(void){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
    uint8_t in[124],out[126];
    while(fread(in,1,124,stdin)==124){SGame g;memcpy(&g,in+1,120);uint8_t *a=in+121;uint16_t seed=a[1]|((uint16_t)a[2]<<8);memset(out,0,126);
        if(in[0]==0)sInit(&g,&seed);
        if(in[0]==1)out[120]=sLegal(&g,a[0],a[1],a[2]);
        if(in[0]==2)out[120]=sMove(&g,a[0],a[1]);
        if(in[0]==3)out[120]=sSwap(&g,a[0],a[1],a[2]);
        if(in[0]==4)out[120]=sReady(&g,a[0]);
        if(in[0]==9)out[120]=sBot(&g,a[0],&seed,out+121);
        memcpy(out,&g,120);out[124]=seed;out[125]=seed>>8;fwrite(out,1,126,stdout);
    }return 0;
}
