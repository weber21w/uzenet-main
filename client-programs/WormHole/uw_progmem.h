#ifndef UW_PROGMEM_H
#define UW_PROGMEM_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __AVR__
#include <avr/pgmspace.h>
#define UW_PSTR(s) PSTR(s)
#define UW_PROGMEM PROGMEM
#define uw_pgm_u32(p) pgm_read_dword(p)
#define uw_memcmp_pgm(r,p,n) memcmp_P(r,p,n)
static inline uint8_t uw_pgm_u8(const void *p){ return pgm_read_byte(p); }
static inline size_t uw_pgm_strlen(const char *p){ return strlen_P(p); }
static inline void uw_pgm_copy(uint8_t *dst,const void *src,size_t n){ memcpy_P(dst,src,n); }
static inline int uw_streq_pgm(const char *ram,const char *pgm){ return strcmp_P(ram,pgm)==0; }
#else
#define UW_PSTR(s) (s)
#define UW_PROGMEM
#define uw_pgm_u32(p) (*(const uint32_t*)(p))
#define uw_memcmp_pgm(r,p,n) memcmp(r,p,n)
static inline uint8_t uw_pgm_u8(const void *p){ return *(const uint8_t*)p; }
static inline size_t uw_pgm_strlen(const char *p){ return strlen(p); }
static inline void uw_pgm_copy(uint8_t *dst,const void *src,size_t n){ memcpy(dst,src,n); }
static inline int uw_streq_pgm(const char *ram,const char *pgm){ return strcmp(ram,pgm)==0; }
#endif

#endif
