#include "hardware.h"
#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>
#if defined(RIG_BENCH_MAC_PROFILE) || defined(RIG_BENCH_STACK_PROFILE)
#define RIG_DIAG_PAGES 8
#elif defined(RIG_BENCH_DIAG_STAGES)
#define RIG_DIAG_PAGES 7
#else
#define RIG_DIAG_PAGES 5
#endif
static uint8_t pages[24*RIG_DIAG_PAGES],valid;
/* COPROC_CMD_DIAG returns page, page count, valid, 0, then 24 data bytes. */
uint8_t RigReadDiagnostics(void){
 valid=0;memset(pages,0,sizeof pages);
 if(!RigBinaryOpen())return 0;
 for(uint8_t page=0;page<RIG_DIAG_PAGES;page++)for(uint8_t attempt=0;attempt<2;attempt++){
  uint8_t r[28];
  if(!RigBinary(0x59,&page,1,r,sizeof r)||r[0]!=page)continue;
  if(r[2]){memcpy(pages+24*page,r+4,24);valid|=1<<page;}
  break;
 }
 RigBinaryClose();
 return (valid&15)==15;
}
uint16_t RigDiagnosticsJson(char *out,uint16_t capacity){
 static const char digits[] PROGMEM="0123456789abcdef";
 int n=snprintf_P(out,capacity,PSTR("{\"version\":1,\"mask\":%u,\"hex\":\""),valid);
 if(n<0 || (unsigned)n+2*sizeof pages+3>capacity)return 0;
 char *p=out+n;
 for(uint8_t i=0;i<sizeof pages;i++){*p++=pgm_read_byte(digits+(pages[i]>>4));*p++=pgm_read_byte(digits+(pages[i]&15));}
 *p++='"';*p++='}';*p=0;return p-out;
}
