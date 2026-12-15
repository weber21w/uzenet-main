#ifndef AVR_PGMSPACE_H
#define AVR_PGMSPACE_H
#include <stdint.h>
#define PROGMEM
#define PSTR(x) (x)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
/* AVR allows byte-aligned flash words; reproduce that without host UB. */
static inline uint16_t pgm_read_word(const void *p){
    const uint8_t *v=p;return v[0]|((uint16_t)v[1]<<8);
}
#endif
