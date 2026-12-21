#ifndef JOUST7800_FLASH_H
#define JOUST7800_FLASH_H

#include "joust7800_types.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#define JOUST_FLASH PROGMEM
#define JOUST_READ_BYTE(table, index) pgm_read_byte(&(table)[index])
#define JOUST_READ_WORD(table, index) pgm_read_word(&(table)[index])
#else
#define JOUST_FLASH
#define JOUST_READ_BYTE(table, index) ((table)[index])
#define JOUST_READ_WORD(table, index) ((table)[index])
#endif

#endif
