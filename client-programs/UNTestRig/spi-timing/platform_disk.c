/* Bounded SPI waits also apply to the normal SD initialization used here. */
#include <avr/io.h>
#include <stdint.h>
volatile uint8_t sd_spi_timeout;
#undef loop_until_bit_is_set
#define loop_until_bit_is_set(reg,bit) do{uint16_t count=65535;while(!bit_is_set(reg,bit)&&--count){}if(!count)sd_spi_timeout=1;}while(0)
#include "diskio.c"
u8 EspSdBlockAddressed(void){return (CardType&CT_BLOCK)!=0;}
