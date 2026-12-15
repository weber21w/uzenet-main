#include <stdint.h>
uint8_t edge_guard[520];
volatile uint8_t phase,go,result;
volatile uint16_t parameters[4];
extern void M18PatchEdgeStrip(uint8_t *,uint16_t,uint16_t,uint8_t);
extern uint8_t JnbCheckCoreAbi4(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t);
static void one(uint8_t line,uint8_t rows,uint16_t p,uint16_t q,uint8_t flags,uint8_t abi){
    parameters[0]=(uint16_t)(edge_guard+8+(uint16_t)line*3);
    parameters[1]=p;parameters[2]=q;parameters[3]=rows|flags;
    phase=1;while(!go);go=0;
    if(abi){
        if(!JnbCheckCoreAbi4((void (*)(void))M18PatchEdgeStrip,parameters[0],p,q,parameters[3])){result=7;for(;;);}
    }else M18PatchEdgeStrip((uint8_t *)parameters[0],p,q,parameters[3]);
    phase=2;while(!go);go=0;
}
int main(void){
    /* All representable aligned pointers and carry boundaries, each mode. */
    for(uint16_t p=0;p<4096;p++)for(uint8_t n=1;n<=8;n++)for(uint8_t f=16;f<=48;f+=16){
        uint16_t q=4095-p;
        uint8_t rows=n;
        if(p+rows>4096)rows=4096-p;
        if(q+rows>4096)rows=4096-q;
        one(0,rows,p*8,q*8,f,0);
    }
    /* Every legal destination, tile row and strip length. */
    for(uint8_t line=0;line<168;line++)for(uint8_t py=0;py<8;py++)
        for(uint8_t n=1;n+py<=8 && n+line<=168;n++)for(uint8_t f=16;f<=48;f+=16)
            one(line,n,0x478+py*8,0x9b8+py*8,f,0);
    one(160,8,0x478,0x9b8,48,1);
    result=165;for(;;);
}
