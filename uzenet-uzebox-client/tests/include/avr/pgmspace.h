#ifndef TEST_PGMSPACE_H
#define TEST_PGMSPACE_H
#include <stdint.h>
extern uint8_t test_flash[65536];
#define pgm_read_byte(address) (test_flash[(uintptr_t)(address)])
#endif
