#ifndef UZENET_RADIO_INPUT_DECODE_H
#define UZENET_RADIO_INPUT_DECODE_H

#include <stdint.h>

typedef struct {
    int8_t dx;
    int8_t dy;
    uint8_t present;
    uint8_t left;
    uint8_t right;
} ur_pointer_packet_t;

/* Decode the standard and extended 16-bit SNES mouse words.  The Uzebox
 * controller convention is active-high after the kernel has inverted the
 * serial inputs.  X/Y use sign-magnitude bytes in the extended word. */
void ur_decode_snes_pointer(uint16_t standard_word, uint16_t extended_word,
                            ur_pointer_packet_t *out);
/* Decode each port before combining: mouse identity/button bits must never
 * become pad shortcuts, and signed axis words cannot be bitwise-ORed. */
uint16_t ur_decode_dual_input(const uint16_t standard[2], const uint16_t extended[2],
                              ur_pointer_packet_t *out);

#endif
