#pragma once
#include <avr/pgmspace.h>
/* Shared UZROMID1 release marker: exact ROM ID8 + little-endian build32. */
static const uint8_t unos_release_identity[20] PROGMEM __attribute__((used))={
    'U','Z','R','O','M','I','D','1','U','N','O','S','0','0','0','1',10,0,0,0
};
