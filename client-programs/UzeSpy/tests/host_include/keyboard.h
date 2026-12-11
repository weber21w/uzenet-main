#ifndef HOST_KEYBOARD_H
#define HOST_KEYBOARD_H
#include <stdbool.h>
#include <uzebox.h>
#define KB_FLAG_SHIFT 0x01
#define KB_FLAG_CTRL  0x02
#define KB_DEL 0x06
#define KB_HOME 0x07
#define KB_BCKSP 0x08
#define KB_TAB 0x09
#define KB_END 0x0a
#define KB_ENTER 0x0d
#define KB_F5 0x12
#define KB_UP 0x1a
#define KB_ESC 0x1b
#define KB_DOWN 0x1c
#define KB_LEFT 0x1d
#define KB_RIGHT 0x1e
void KeyboardPoll(void);
bool KeyboardHasKey(void);
u8 KeyboardGetKey(bool shifted);
u8 KeyboardGetModifiers(void);
#endif
