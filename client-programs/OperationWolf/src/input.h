#pragma once
#include <stdint.h>

enum { OW_FIRE=1, OW_GRENADE=2, OW_START=4, OW_SELECT=8, OW_DEBUG_LIFE=16, OW_DEBUG_STAGE=32 };
/* Full source coordinates, never screen-scaled or device-specific on the wire. */
typedef struct { uint8_t x,y,buttons,reserved; } WolfInput;
/* The last six bytes mirror the source's 4.4 speed and fractional-step state. */
typedef struct { uint8_t x,y,velocity,counter,step,minimum,maximum,period; } WolfAim;
enum { OW_PAD_UP=16, OW_PAD_DOWN=32, OW_PAD_LEFT=64, OW_PAD_RIGHT=128,
       OW_PAD_B=1, OW_PAD_A=256, OW_PAD_START=8, OW_PAD_SELECT=4,
       OW_MOUSE_LEFT=512, OW_MOUSE_RIGHT=256, OW_MOUSE_SIGNATURE=32768 };

void WolfInputDecode(WolfAim *aim,uint16_t buttons,uint16_t motion,WolfInput *out);
void WolfAimPad(WolfAim *aim,uint8_t directions);
void WolfInputPoll(WolfInput out[2]);
void WolfInputReset(uint8_t players);
extern volatile uint8_t wolf_mouse_ports;
