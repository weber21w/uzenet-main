/* SPDX-License-Identifier: GPL-3.0-or-later
 * GPIO reader adapted from UzeMOD/player_common/player_input.c. */
#ifndef BROWSER_INPUT_H
#define BROWSER_INPUT_H
#include <stdint.h>
#include "player_keyboard.h"
typedef struct {uint16_t buttons,x;uint8_t y,mouse,mouse_buttons,key;} BrowserInput;
void BrowserInputInit(void);
void BrowserInputRead(BrowserInput *out);
void BrowserInputKeyConsumed(void);
#endif
