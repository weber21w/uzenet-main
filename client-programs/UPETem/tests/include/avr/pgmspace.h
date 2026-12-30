#ifndef AVR_PGMSPACE_HOST_TEST_H
#define AVR_PGMSPACE_HOST_TEST_H
#define PROGMEM
#define pgm_read_byte(p) (*(const unsigned char*)(p))
#define pgm_read_word(p) (*(const unsigned short*)(p))
#endif
