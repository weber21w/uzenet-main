#ifndef CC_MOUSE_INPUT_H
#define CC_MOUSE_INPUT_H
#include <stdint.h>
/* Low word is shifted LSB-first by our direct SNES reader. Ignore button and
   sensitivity bits; validate all eight zero prefix bits and all signature bits. */
static uint8_t ccMouseSignature(uint16_t raw){return (raw&0xf0ffU)==0x8000U;}
static int16_t ccMouseDelta(uint8_t raw){return raw&128?-(int16_t)(raw&127):raw&127;}
#endif
