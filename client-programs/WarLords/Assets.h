#ifndef WARLORDS_ASSETS_H
#define WARLORDS_ASSETS_H
#include <stdint.h>
#ifdef WL_HOST_TEST
#define WL_FLASH
#define WL_BYTE(p) (*(const uint8_t*)(p))
#define WL_WORD(p) (*(const uint16_t*)(p))
#else
#include <avr/pgmspace.h>
#define WL_FLASH PROGMEM
#define WL_BYTE(p) pgm_read_byte(p)
#define WL_WORD(p) pgm_read_word(p)
#endif
extern const uint8_t wl_classic_map[] WL_FLASH;
extern const uint8_t wl_classic_index[] WL_FLASH;
extern const uint16_t wl_classic_cells[] WL_FLASH;
extern const uint8_t wl_fort_index[] WL_FLASH;
extern const uint16_t wl_fort_cells[] WL_FLASH;
extern const unsigned char field_map_new[] WL_FLASH;
extern const unsigned char field_tiles[] WL_FLASH;
extern const unsigned char sprite_tiles[] WL_FLASH;
extern const unsigned char title_map[] WL_FLASH;
extern const unsigned char title_tiles[] WL_FLASH;
#endif
