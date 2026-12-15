#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include "../data/audio/layout.h"
#include "../gameplay/jnb_hud_vram.h"
volatile uint8_t phase,go,result;
volatile uint16_t parameters[4];
extern uint8_t SpiRamInit(void);
extern uint8_t JnbCheckCoreAbi4(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t);
static void one(uint8_t score,uint16_t base,uint8_t col,uint8_t abi){
    parameters[0]=(uint16_t)(jnb_audio_digits_rows+(score/10)*8);
    parameters[1]=(uint16_t)(jnb_audio_digits_rows+(score%10)*8);
    parameters[2]=base;parameters[3]=22528u+col*2u;
    phase=1;while(!go);go=0;
    if(abi){if(!JnbCheckCoreAbi4((void (*)(void))JnbWriteHudRows,parameters[0],parameters[1],base,parameters[3])){result=7;for(;;);}}
    else JnbWriteHudRows((const uint16_t *)parameters[0],(const uint16_t *)parameters[1],base,parameters[3]);
    phase=2;while(!go);go=0;
}
int main(void){
    PORTD|=_BV(PD6);DDRD|=_BV(PD6);
    if(!SpiRamInit()){result=9;for(;;);}
    const uint16_t bases[]={0,0x1234,0xfff8};
    const uint8_t columns[]={3,10,17,24};
    for(uint8_t score=0;score<100;score++)for(uint8_t b=0;b<3;b++)for(uint8_t c=0;c<4;c++)one(score,bases[b],columns[c],0);
    one(98,0xfff8,24,1);result=165;for(;;);
}
