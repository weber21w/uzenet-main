#ifndef SHIM_OSD_H
#define SHIM_OSD_H
#include <stdint.h>
typedef uint8_t UINT8;typedef int8_t INT8;typedef uint16_t UINT16;typedef int16_t INT16;typedef uint32_t UINT32;typedef int32_t INT32;
typedef union { uint32_t d;struct{uint16_t l,h;}w;struct{uint8_t l,h,h2,h3;}b;} PAIR;

#endif
