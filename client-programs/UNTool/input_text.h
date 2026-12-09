#ifndef INPUT_TEXT_H
#define INPUT_TEXT_H

#include "uzebox.h"
#include <avr/pgmspace.h>

u8 InputTextPrompt(char* dst,u8 maxlen,u8 hidden,PGM_P title);
u8 InputText(char* dst,u8 maxlen,u8 hidden);
u8 InputWifiPassword(char* dst,u8 maxlen,const char* ssid);
u8 InputInviteCode(char code[25]);

#define INPUT_TEXT_KEYBOARD_COLS 13
#define INPUT_TEXT_KEYBOARD_ROWS 5
#define INPUT_TEXT_CAPS 2
void InputTextKeyboardMove(u16 pressed,u8* cx,u8* cy);
char InputTextKeyAt(u8 index,u8 upper);
void InputTextConsoleKeyboard(u8 cx,u8 cy,u8 upper,u8 blink);

#endif
