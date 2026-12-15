#ifndef BONE_TEST_PGMSPACE_H
#define BONE_TEST_PGMSPACE_H
/* Native address space retains typed pointers, including flash pointer tables. */
#define PROGMEM
#define pgm_read_byte(address) (*(const unsigned char *)(address))
#define pgm_read_word(address) (*(address))
#endif
