#ifndef DOOM_HOST_PGMSPACE_H
#define DOOM_HOST_PGMSPACE_H
#include <stdint.h>
#include <string.h>
#define PROGMEM
#define PSTR(s) (s)
#define memcpy_P memcpy
#define memset_P memset
#define pgm_read_byte(p) (*(const uint8_t *)(p))
static inline uint16_t doom_host_word(const void *p){uint16_t v;memcpy(&v,p,2);return v;}
static inline uint32_t doom_host_dword(const void *p){uint32_t v;memcpy(&v,p,4);return v;}
#define pgm_read_word(p) __builtin_choose_expr(__builtin_classify_type(*(p))==5,*(p),doom_host_word(p))
#define pgm_read_dword(p) doom_host_dword(p)
#endif
