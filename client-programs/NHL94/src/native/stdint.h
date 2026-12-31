#ifdef __VMCC__
#pragma once
typedef unsigned char uint8_t;typedef signed char int8_t;typedef unsigned short uint16_t;typedef short int16_t;typedef unsigned int uint32_t;typedef int int32_t;

#else
#include_next <stdint.h>
#endif
