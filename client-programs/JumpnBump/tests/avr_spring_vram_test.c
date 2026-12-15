#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include "../data/audio/layout.h"
#include "../gameplay/jnb_spring_vram.h"
extern uint8_t SpiRamInit(void);
extern void SpiRamSeqWriteStart(uint8_t,uint16_t);
extern void SpiRamSeqWriteU8(uint8_t);
extern void SpiRamSeqWriteEnd(void);
extern uint16_t JnbMeasureCoreCall(void (*)(void),uint16_t,uint16_t,uint16_t);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
volatile uint8_t phase,go,result;
volatile uint32_t clocks[2];
static void reference(const uint16_t *rows,uint16_t base){
    for(uint8_t line=0;line<16;line++){
        SpiRamSeqWriteStart(0,JNB_SPRING_ROW_START+(uint16_t)line*JNB_SPRING_ROW_STRIDE);
        for(uint8_t col=0;col<3;col++){
            uint16_t p=base+pgm_read_word(rows+(line>>3)*24+col*8+(line&7));
            SpiRamSeqWriteU8(p);SpiRamSeqWriteU8(p>>8);
        }
        SpiRamSeqWriteEnd();
    }
}
int main(void){
    PORTD|=_BV(PD6);DDRD|=_BV(PD6); /* SD inactive. */
    if(!SpiRamInit()){result=90;for(;;);}
    TCCR1B=_BV(CS10);phase=1;
    const uint16_t bases[]={0,0x1234,0xfff8};
    for(uint8_t mode=0;mode<2;mode++)for(uint8_t f=0;f<6;f++)for(uint8_t b=0;b<3;b++){
        while(!go);go=0;
        clocks[mode]+=JnbMeasureCoreCall((void (*)(void))(mode?reference:JnbWriteSpringRows),(uint16_t)(jnb_audio_spring_rows+48*f),bases[b],0);
        phase++;
    }
    while(!go);go=0;
    if(!JnbCheckCoreAbi((void (*)(void))JnbWriteSpringRows,(uint16_t)jnb_audio_spring_rows,0x1234)){result=91;for(;;);}
    phase++;
    while(!go);result=165;for(;;);
}
