#include <stdio.h>
#include "../mouse_input.h"
int main(void){for(unsigned i=0;i<65536;i++)if(ccMouseSignature(i)!=((i&0xf0ffU)==0x8000U))return 1;
    if(ccMouseSignature(0xffff) || ccMouseSignature(0x8001) || ccMouseSignature(0x9000) || ccMouseSignature(256))return 2;
    for(unsigned speed=0;speed<4;speed++)for(unsigned b=0;b<4;b++)if(!ccMouseSignature(0x8000|(speed<<10)|(b<<8)))return 3;
    for(unsigned i=0;i<256;i++)if(ccMouseDelta(i)!=((i&128)?-(int)(i&127):(int)i))return 4;
    puts("Mouse header, both buttons, sensitivity bits and all signed-magnitude axis values: PASS");return 0;}
