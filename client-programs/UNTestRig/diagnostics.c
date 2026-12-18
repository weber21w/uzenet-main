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
static int8_t hex(uint8_t c){
 if(c>='0'&&c<='9')return c-'0';
 if(c>='a'&&c<='f')return c-'a'+10;
 return -1;
}
void RigDiagnosticLine(const char *line){
 if(strncmp_P(line,PSTR("+UNDIAG:"),8)||line[8]<'0'||line[8]>='0'+RIG_DIAG_PAGES||line[9]!=','||strlen(line)!=58)return;
 uint8_t page=line[8]-'0',decoded[24];
 for(uint8_t i=0;i<24;i++){
  int8_t a=hex(line[10+2*i]),b=hex(line[11+2*i]);if(a<0||b<0)return;
  decoded[i]=(uint8_t)(a*16+b);
 }
 memcpy(pages+24*page,decoded,24);valid|=1<<page;
}
uint8_t RigReadDiagnostics(void){
 valid=0;memset(pages,0,sizeof pages);
 return RigAt("AT+UNDIAG?",60)&&(valid&15)==15;
}
uint16_t RigDiagnosticsJson(char *out,uint16_t capacity){
 static const char digits[] PROGMEM="0123456789abcdef";
 int n=snprintf_P(out,capacity,PSTR("{\"version\":1,\"mask\":%u,\"hex\":\""),valid);
 if(n<0 || (unsigned)n+2*sizeof pages+3>capacity)return 0;
 char *p=out+n;
 for(uint8_t i=0;i<sizeof pages;i++){*p++=pgm_read_byte(digits+(pages[i]>>4));*p++=pgm_read_byte(digits+(pages[i]&15));}
 *p++='"';*p++='}';*p=0;return p-out;
}
