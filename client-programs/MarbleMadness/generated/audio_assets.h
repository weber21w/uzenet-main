#pragma once
#include <stdint.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
extern const uint8_t audio_data_8048[3169] PROGMEM;
extern const uint8_t audio_data_a2f5[11] PROGMEM;
extern const uint8_t audio_data_a6b1[38] PROGMEM;
extern const uint8_t audio_data_a719[16] PROGMEM;
extern const uint8_t audio_data_a87d[516] PROGMEM;
