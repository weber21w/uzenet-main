#include <avr/io.h>
#include <stdint.h>
#include <avr/interrupt.h>
#ifdef JNB_SPI_TEST_IRQ
volatile uint16_t bulk_interrupts;
ISR(TIMER1_OVF_vect){bulk_interrupts++;}
#endif
uint8_t bulk_buffer[2340];
volatile uint8_t phase,go,result,bulk_write;
volatile uint16_t parameters[4]; /* bank, address, buffer pointer, length */
extern uint8_t SpiRamInit(void);
extern void SpiRamReadInto(uint8_t,uint16_t,void *,uint16_t);
extern void SpiRamWriteFrom(uint8_t,uint16_t,const void *,uint16_t);
extern uint8_t CheckBulkAbi(void);
static void one(uint32_t address,uint16_t len,uint8_t offset,uint8_t write,uint8_t abi){
 parameters[0]=address>>16;parameters[1]=address;parameters[2]=(uint16_t)(bulk_buffer+16+offset);parameters[3]=len;
 bulk_write=write;phase=1;while(!go);go=0;
 if(abi){if(!CheckBulkAbi()){result=7;for(;;);}}
 else if(write)SpiRamWriteFrom(parameters[0],parameters[1],(void *)parameters[2],len);
 else SpiRamReadInto(parameters[0],parameters[1],(void *)parameters[2],len);
#ifdef JNB_SPI_TEST_IRQ
 if(!(SREG&_BV(SREG_I))){result=8;for(;;);}
#endif
 phase=2;while(!go);go=0;
}
int main(void){
 PORTD|=_BV(PD6);DDRD|=_BV(PD6);
 if(!SpiRamInit()){result=9;for(;;);}
#ifdef JNB_SPI_TEST_IRQ
 TCCR1B=_BV(CS10);TIMSK1=_BV(TOIE1);sei();
#endif
 const uint32_t addr[]={0,0xffff,0x1fffc,0x3ffffa};
 const uint16_t lengths[]={1,2,3,7,8,15,16,31,32,63,64,88,135,255,256,257,511,512,513,1023,1024,2047,2048,2304};
 for(uint16_t n=1;n<=512;n++)for(uint8_t a=0;a<4;a++)for(uint8_t w=0;w<2;w++)one(addr[a],n,n&15,w,0);
 for(uint8_t o=0;o<16;o++)for(uint8_t n=0;n<24;n++)for(uint8_t a=0;a<4;a++)for(uint8_t w=0;w<2;w++)one(addr[a],lengths[n],o,w,0);
 for(uint8_t bank=0;bank<64;bank++)for(uint8_t w=0;w<2;w++)one(((uint32_t)bank<<16)|0xffc0,135,bank&15,w,0);
 const uint16_t abi_lengths[]={1,135,512,2304};
 for(uint8_t n=0;n<4;n++)for(uint8_t w=0;w<2;w++)one(0x3ffff0,abi_lengths[n],15,w,1);
#ifdef JNB_SPI_TEST_IRQ
 if(!bulk_interrupts){result=10;for(;;);}
#endif
 result=165;for(;;);
}
