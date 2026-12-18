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
    uint8_t in[224],out[228];
    while(fread(in,1,224,stdin)==224){BGame g;BWork w;memcpy(&g,in+1,218);uint8_t *a=in+219;uint16_t seed=a[1]|((uint16_t)a[2]<<8);memset(out,0,228);
        if(in[0]==0)out[218]=bLegal(&g,a[0],a[1],a[2],a[3],a[4]);
        if(in[0]==1){out[218]=bBot(&g,a[0],&seed,&w,out+219);out[222]=seed;out[223]=seed>>8;}
        if(in[0]==2)out[218]=bPlace(&g,a[0],a[1],a[2],a[3]);
        if(in[0]==3)out[218]=bPass(&g,&w);
        memcpy(out,&g,218);for(uint8_t p=0;p<4;p++)out[224+p]=bScore(&g,p);fwrite(out,1,228,stdout);
    }return 0;
}
