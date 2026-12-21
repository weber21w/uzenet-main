#ifndef JOUST_UZEBOX_INPUT_H
#define JOUST_UZEBOX_INPUT_H

#include "joust7800_platform.h"
#include "joust7800_types.h"

#define JOUST_UZEBOX_BTN_UP     0x0001u
#define JOUST_UZEBOX_BTN_DOWN   0x0002u
#define JOUST_UZEBOX_BTN_LEFT   0x0004u
#define JOUST_UZEBOX_BTN_RIGHT  0x0008u
#define JOUST_UZEBOX_BTN_A      0x0010u
#define JOUST_UZEBOX_BTN_B      0x0020u
#define JOUST_UZEBOX_BTN_START  0x0040u
#define JOUST_UZEBOX_BTN_SELECT 0x0080u
#define JOUST_UZEBOX_BTN_RESET  0x0100u

#define JOUST_UZEBOX_SWCHA_NEUTRAL 0xFFu
#define JOUST_UZEBOX_FIRE_NEUTRAL 0x80u
#define JOUST_UZEBOX_SWITCH_NEUTRAL 0xFFu

typedef struct UzeboxRawInput {
	u16 p0_buttons;
	u16 p1_buttons;
} UzeboxRawInput;

InputState UzeboxInput_MapRawTo7800(const UzeboxRawInput *raw);
UzeboxRawInput UzeboxInput_ReadRaw(void);
void UzeboxInput_ReadAndApply(void);

#endif
