/* Portable pixel-exact reference for the AVR nibble merger. */
#include "merge.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#elif !defined(pgm_read_byte)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
void StockMergeRoiReference(uint8_t *dst,const uint8_t *src,const uint8_t *mask,uint8_t rows,uint8_t cols,uint8_t flags){
 for(uint8_t y=0;y<rows;y++){
  for(uint8_t x=0;x<cols;x++){
   uint8_t value=(flags&1)?(src[x]<<4)|(src[x+1]>>4):src[x];
   if(flags&2){uint8_t under=pgm_read_byte(mask+x);if(under&240)value&=15;if(under&15)value&=240;}
   uint8_t old=dst[x];if(value&240)old&=15;if(value&15)old&=240;dst[x]=old|value;
  }
  dst+=4;src+=6;if(flags&2)mask+=4;
 }
}
