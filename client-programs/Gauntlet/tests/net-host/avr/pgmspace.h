#pragma once
#include <string.h>
#define PROGMEM
#define PSTR(x) (x)
#define pgm_read_byte(x) (*(const unsigned char *)(x))
#define memcpy_P memcpy
#define memcmp_P memcmp
