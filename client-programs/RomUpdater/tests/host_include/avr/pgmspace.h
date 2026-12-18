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
#define memcpy_P(d,s,n) memcpy((d),(s),(n))
typedef const char *PGM_P;
#define strcmp_P strcmp
#define strncmp_P strncmp
#define strcpy_P strcpy
#define strstr_P strstr
#define strcasecmp_P strcasecmp
#define strncasecmp_P strncasecmp
#define sprintf_P sprintf
#define snprintf_P snprintf
#endif
