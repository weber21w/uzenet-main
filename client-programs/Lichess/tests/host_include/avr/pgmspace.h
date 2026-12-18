#ifndef HOST_AVR_PGMSPACE_H
#define HOST_AVR_PGMSPACE_H

#include <string.h>

#define PROGMEM
#define PSTR(value) (value)
#define pgm_read_byte(address) (*(const unsigned char *)(address))
#define memcpy_P(destination, source, length) \
	memcpy((destination), (source), (length))

#endif
