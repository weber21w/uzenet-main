#include "radio_input_decode.h"

static int8_t signed_magnitude(uint8_t value)
{
    int8_t magnitude = (int8_t)(value & 0x7fu);
    return (value & 0x80u) ? (int8_t)-magnitude : magnitude;
}

void ur_decode_snes_pointer(uint16_t standard_word, uint16_t extended_word,
                            ur_pointer_packet_t *out)
{
    if(!out) return;
    /* Eight reserved zero bits, four mouse ID bits, then speed/buttons.
     * A keyboard/unknown device's high bit alone is not a mouse signature. */
    out->present = (standard_word & 0xf0ffu) == 0x8000u ? 1u : 0u;
    out->left = (standard_word & 0x0200u) ? 1u : 0u;
    out->right = (standard_word & 0x0100u) ? 1u : 0u;
    if(!out->present){
        out->dx = 0;
        out->dy = 0;
        out->left = 0u;
        out->right = 0u;
        return;
    }
    out->dx = signed_magnitude((uint8_t)extended_word);
    out->dy = signed_magnitude((uint8_t)(extended_word >> 8));
}

uint16_t ur_decode_dual_input(const uint16_t standard[2],const uint16_t extended[2],
                              ur_pointer_packet_t *out)
{
    uint16_t buttons=0u;
    int16_t dx=0,dy=0;
    out->present=out->left=out->right=0u;
    for(uint8_t port=0u;port<2u;++port){
        ur_pointer_packet_t packet;
        ur_decode_snes_pointer(standard[port],extended[port],&packet);
        if(packet.present){
            out->present=1u;
            out->left |= packet.left;out->right |= packet.right;
            dx+=packet.dx;dy+=packet.dy;
        }else if(!(standard[port]&0xf000u)) buttons |= standard[port];
    }
    out->dx=dx>127?127:dx< -127?-127:(int8_t)dx;
    out->dy=dy>127?127:dy< -127?-127:(int8_t)dy;
    return buttons;
}
