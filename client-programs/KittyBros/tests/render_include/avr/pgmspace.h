#ifndef KITTY_HOST_PGM_H
#define KITTY_HOST_PGM_H
#include <stdint.h>
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#define memcpy_P(d,s,n) memcpy(d,s,n)
#endif
