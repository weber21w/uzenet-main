#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>
uint8_t span_tiles[2304];
#define V(n,k) (((n)*31+(k)*17)&255)
#define PIX(n) V(n,0),V(n,1),V(n,2),V(n,3),V(n,4),V(n,5),V(n,6),V(n,7),V(n,8),V(n,9),V(n,10),V(n,11),V(n,12),V(n,13),V(n,14),V(n,15)
const uint8_t span_pixels[256] PROGMEM={PIX(0),PIX(1),PIX(2),PIX(3),PIX(4),PIX(5),PIX(6),PIX(7),PIX(8),PIX(9),PIX(10),PIX(11),PIX(12),PIX(13),PIX(14),PIX(15)};
volatile uint8_t phase,go,result;
volatile uint16_t parameters[5];
volatile uint16_t pixel_base;
extern uint8_t SpiRamInit(void);
extern void JnbFetchBackgroundSpan(uint16_t,uint8_t,uint8_t,uint8_t *,uint8_t);
extern uint8_t JnbCheckCoreAbi5(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t,uint16_t);
static void one(uint16_t a,uint8_t bank,uint8_t rows,uint8_t py,uint8_t cols,uint8_t abi){
    parameters[0]=a;parameters[1]=bank;parameters[2]=rows;parameters[3]=(uint16_t)(span_tiles+py*8);parameters[4]=cols;
    phase=1;while(!go);go=0;
    if(abi){
        if(!JnbCheckCoreAbi5((void (*)(void))JnbFetchBackgroundSpan,a,bank,rows,parameters[3],cols)){result=7;for(;;);}
    }else JnbFetchBackgroundSpan(a,bank,rows,(uint8_t *)parameters[3],cols);
    phase=2;while(!go);go=0;
}
int main(void){
    PORTD|=_BV(PD6);DDRD|=_BV(PD6);
    if(!SpiRamInit()){result=9;for(;;);}
    pixel_base=(uint16_t)span_pixels;
    const uint16_t addresses[]={0,0x1234,0xfff8,0xffac};
    for(uint8_t cols=1;cols<=31;cols++)for(uint8_t rows=1;rows<=8;rows++)for(uint8_t py=0;py+rows<=8;py++)
        for(uint8_t bank=0;bank<2;bank++)for(uint8_t a=0;a<4;a++)one(addresses[a],bank,rows,py,cols,0);
    one(0x1234,0,8,0,31,1);
    result=165;for(;;);
}
