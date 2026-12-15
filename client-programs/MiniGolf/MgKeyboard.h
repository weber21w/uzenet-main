#ifndef MG_KEYBOARD_H
#define MG_KEYBOARD_H
#include <uzebox.h>
void MgKeyboardInit(void);
void MgKeyboardPoll(u8 mask);
u8 MgKeyboardGet(u8 port);
u8 MgKeyboardDecode(u8 port,u8 scan);
#endif
