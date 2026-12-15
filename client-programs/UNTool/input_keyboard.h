#ifndef INPUT_KEYBOARD_H
#define INPUT_KEYBOARD_H
#include <uzebox.h>
/* Uzebox PS/2 adapter, PS/2 set 2. Each port has independent modifiers. */
void InputKeyboardBegin(void);
void InputKeyboardEnd(void);
u8 InputKeyboardGet(u8 port);
u8 InputKeyboardDecode(u8 port,u8 scan);
u16 InputPad(void);
u16 InputMenu(void);
u16 InputChooseAB(void);
u16 InputChooseABSelect(void);
void InputWaitA(void);
#endif
