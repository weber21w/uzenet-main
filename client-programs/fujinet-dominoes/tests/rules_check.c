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
    uint8_t in[185],out[185];
    while(fread(in,1,185,stdin)==185){DGame g;memcpy(&g,in+1,181);uint8_t *a=in+182;memset(out,0,185);uint16_t seed=a[1]|((uint16_t)a[2]<<8);
        if(in[0]==0)dInit(&g,a[0],&seed);
        if(in[0]==1)out[181]=dLegal(&g,a[0],a[1],a[2]);
        if(in[0]==2)out[181]=dPlay(&g,a[0],a[1]);
        if(in[0]==3)out[181]=dDraw(&g);
        if(in[0]==8)out[181]=dPass(&g);
        if(in[0]==9)out[181]=dBot(&g,a[0],out+182);
        memcpy(out,&g,181);if(in[0]==0){out[182]=seed;out[183]=seed>>8;}fwrite(out,1,185,stdout);
    }return 0;
}
