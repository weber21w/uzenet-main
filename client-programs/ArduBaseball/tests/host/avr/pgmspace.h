#pragma once
#include <stdint.h>
#include <string.h>
#define PROGMEM
#define PSTR(x) x
#define pgm_read_byte(x) (*(const uint8_t*)(x))
#define pgm_read_word(x) (*(const uint16_t*)(x))
#define pgm_read_ptr(x) (*(const void* const*)(x))
#define strlen_P strlen
