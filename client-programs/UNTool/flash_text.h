#ifndef FLASH_TEXT_H
#define FLASH_TEXT_H
#include "uzebox.h"
#include <avr/pgmspace.h>
/* Dense result enums index a NUL-separated flash string list. The last
 * entry is the fallback, including negative/out-of-range enum values. */
static PGM_P __attribute__((noinline)) FlashText(PGM_P text,unsigned int index,u8 last){
    if(index>last) index=last;
    while(index--) while(pgm_read_byte(text++)){}
    return text;
}
#endif
