#ifndef AVR_PGMSPACE_H
#define AVR_PGMSPACE_H
#include <stdint.h>
#include <string.h>
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
static inline uintptr_t host_pgm_read_word(const void *p){ uintptr_t v=0; memcpy(&v,p,sizeof(v)); return v; }
#define pgm_read_word(p) host_pgm_read_word(p)
#define strlen_P(p) strlen(p)
#define memcmp_P(d,s,n) memcmp((d),(s),(n))
#define memcpy_P(d,s,n) memcpy((d),(s),(n))
#endif
