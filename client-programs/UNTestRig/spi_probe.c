#include "spi_probe.h"
#include <stdio.h>
#ifdef RIG_SPI_HOST_TEST
#define PSTR(s) (s)
#define snprintf_P snprintf
#else
#include <avr/pgmspace.h>
#endif
RigSpiFailure rig_spi_failure;
RigSpiReport rig_spi_report;
uint16_t RigSpiJson(char *out,uint16_t capacity){
 if(!rig_spi_report.ready)return 0;
 int n=snprintf_P(out,capacity,PSTR("{\"timed\":%u,\"fast\":%u,\"slow\":%u,\"address\":%lu,\"expected\":%u,\"actual\":%u}"),
 rig_spi_report.timed,rig_spi_report.fast,rig_spi_report.slow,(unsigned long)rig_spi_failure.address,rig_spi_failure.expected,rig_spi_failure.actual);
 return n>0&&(unsigned)n<capacity?(uint16_t)n:0;
}
#ifdef RIG_SPI_HOST_TEST
extern void RigSpiBusBegin(uint8_t slow);
extern void RigSpiBusEnd(void);
extern void RigSpiSelect(uint8_t active);
extern uint8_t RigSpiByte(uint8_t value,uint8_t *read);
#else
#include <avr/io.h>
static uint8_t saved_control,saved_speed;
static void RigSpiBusBegin(uint8_t slow){
 saved_control=SPCR;saved_speed=SPSR;
 PORTD|=_BV(PD6);DDRD|=_BV(PD6); /* Release the SD before selecting RAM. */
 PORTA|=_BV(PA4);DDRA|=_BV(PA4);DDRB|=_BV(PB7)|_BV(PB5);
 SPCR=_BV(SPE)|_BV(MSTR);SPSR=slow?0:_BV(SPI2X);
 (void)SPSR;(void)SPDR;
}
static void RigSpiBusEnd(void){PORTA|=_BV(PA4);SPCR=saved_control;SPSR=saved_speed;}
static void RigSpiSelect(uint8_t active){if(active)PORTA&=~_BV(PA4);else PORTA|=_BV(PA4);}
static uint8_t RigSpiByte(uint8_t value,uint8_t *read){
 uint16_t remaining=65535;
 (void)SPSR;(void)SPDR;SPDR=value;
 while(!(SPSR&_BV(SPIF)))if(!--remaining)return 0;
 *read=SPDR;return 1;
}
#endif
static uint8_t access(uint32_t address,uint8_t write,uint8_t *data){
 uint8_t ignored=0,ok;
 RigSpiSelect(1);
 ok=RigSpiByte(write?2:3,&ignored)&&RigSpiByte(address>>16,&ignored)&&
    RigSpiByte(address>>8,&ignored)&&RigSpiByte(address,&ignored)&&
    RigSpiByte(write?*data:255,&ignored);
 RigSpiSelect(0);if(!write)*data=ignored;return ok;
}
static uint32_t address_at(uint8_t index){return index==34?1:index==33?65536UL:(uint32_t)index*3989UL;}
static uint8_t pattern(uint32_t address){return (uint8_t)(address^((address>>16)*0x5a));}
uint8_t RigSpiReference(uint8_t slow){
 uint8_t saved[35],count=0,result=1,value;
 uint32_t address;
 RigSpiBusBegin(slow);
 /* RSTIO does not alter the SRAM array. In SDI the MISO pin is an input
  * during commands; a weak pull-up supplies the other high reset bit. */
 uint8_t ignored;
#ifndef RIG_SPI_HOST_TEST
 uint8_t port=PORTB;PORTB|=_BV(PB6);
#endif
 RigSpiSelect(1);result=RigSpiByte(255,&ignored)?1:2;RigSpiSelect(0);
#ifndef RIG_SPI_HOST_TEST
 PORTB=port;
#endif
 for(uint8_t i=0;i<35&&result==1;i++){
  address=address_at(i);
  if(!access(address,0,&saved[count])){result=2;break;}
  value=pattern(address);count++;
  if(!access(address,1,&value)){result=2;break;}
 }
 if(result==1)for(uint8_t i=0;i<count;i++){
  address=address_at(i);value=0;
  if(!access(address,0,&value)){result=2;break;}
  if(value!=pattern(address)){
   rig_spi_failure.address=address;rig_spi_failure.expected=pattern(address);
   rig_spi_failure.actual=value;result=0;break;
  }
 }
 /* Reverse restoration also handles aliased addresses on undersized chips. */
 while(count){count--;address=address_at(count);value=saved[count];
  if(!access(address,1,&value))result=2;
 }
 RigSpiBusEnd();return result;
}
