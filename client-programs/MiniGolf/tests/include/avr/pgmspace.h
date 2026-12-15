#ifndef HOST_PGM_H
#define HOST_PGM_H
#include <stdint.h>
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(p))
#define memcpy_P memcpy
#endif
