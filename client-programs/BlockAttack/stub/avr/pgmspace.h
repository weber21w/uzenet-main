#ifndef AVR_PGMSPACE_H
#define AVR_PGMSPACE_H
#define PROGMEM
#define pgm_read_byte(addr) (*(const unsigned char *)(addr))
#define pgm_read_word(addr) (*(const unsigned short *)(addr))
#endif
