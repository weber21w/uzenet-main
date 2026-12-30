/* Rational native clock: admit 455 logical samples per 456 video fields.
 * Sole caller owns *phase, initially zero and always in [0,455]. No IRQ
 * masking, SPI or waiting. Placement in the input/event pipeline is separate
 * integration work; this helper alone does not establish cadence parity. */
#ifndef PRIMALRAGE_CADENCE_H
#define PRIMALRAGE_CADENCE_H
#include <stdint.h>
static inline uint8_t PrimalCadenceAdmit(uint16_t *phase){
    uint16_t next=*phase+1;
    if(next==456){*phase=0;return 0;}
    *phase=next;return 1;
}
#endif
