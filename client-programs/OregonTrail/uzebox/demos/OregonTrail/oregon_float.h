#pragma once
#include <stdint.h>
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Oregon FAC byte arithmetic requires a little-endian target
#endif

/* Applesoft FAC: 32 mantissa bits plus its eight-bit extension, not IEEE float.
 * Source operators retain this extension until a BASIC store/stack round. */
typedef struct __attribute__((packed)) {
    uint64_t mantissa;
    uint8_t exponent, negative;
} OregonFloat;
void OregonFloatLoad(OregonFloat *value,const uint8_t stored[5]);
void OregonFloatStore(OregonFloat *value,uint8_t stored[5]);
void OregonFloatAdd(OregonFloat *value,const uint8_t operand[5]);
void OregonFloatSubtract(OregonFloat *value,const uint8_t operand[5]);
void OregonFloatMultiply(OregonFloat *value,const uint8_t operand[5]);
void OregonFloatDivide(OregonFloat *value,const uint8_t operand[5]);
/* Integer conversion for the game's signed 32-bit quantity range. */
void OregonFloatFromInteger(OregonFloat *value,int32_t integer);
int32_t OregonFloatFloor(const OregonFloat *value);

/* Stored-number BASIC expression nodes round through five bytes. */
void OregonNumberInteger(uint8_t out[5],int32_t integer);
int8_t OregonNumberCompare(const uint8_t left[5],const uint8_t right[5]);
/* op0 add,1 subtract,2 multiply,3 divide; operands may alias the result. */
void OregonNumberOperation(uint8_t out[5],const uint8_t left[5],const uint8_t right[5],uint8_t op);
/* Positive STR$/VAL roundtrip used by TOMB.SEQ, including nine-digit FOUT
 * scaling and FIN's rounded divide-by-ten steps. */
void OregonNumberTextRoundtrip(uint8_t out[5],const uint8_t value[5]);

/* Original positive FOUT text and FIN parsing for the disk's numeric records. */
void OregonNumberToText(char out[16],const uint8_t value[5]);
void OregonNumberFromText(uint8_t out[5],const char *text);
