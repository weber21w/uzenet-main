#pragma once
#include <stdint.h>

/* Exact native zero-page04/05/06 order. All three bytes are deterministic
   state; input07..0C belongs to the caller and is never modified here. */
typedef struct __attribute__((packed)) {uint8_t head,middle,tail;} MmNativeRng;
/* ADC operand order in FC22:0B,0C,07,08,09,0A, then literal13. */
typedef struct __attribute__((packed)) {
    uint8_t pad0b,pad0c,aux07,aux08,aux09,clock;
} MmNativeRngInput;
typedef char MmNativeRngSize[sizeof(MmNativeRng)==3?1:-1];
typedef char MmNativeRngInputSize[sizeof(MmNativeRngInput)==6?1:-1];

/* Nonnull, disjoint state/input. Returns new04. Entry carry cannot affect
   FC22's bit6 feedback; carry from the high-byte rotate survives INC and is
   consumed by the first ADC. Update timing/entropy ownership is separate. */
uint8_t MmNativeRngNext(MmNativeRng *state,const MmNativeRngInput *input);
