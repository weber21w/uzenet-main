#ifndef AMOEBAX_INPUT_H
#define AMOEBAX_INPUT_H

#include <uzebox.h>

/* Read both controller ports using the UzeVBP-proven SNES mouse timing and
 * translate an identified mouse into ordinary Amoebax joypad actions. */
void AX_InputInit(void);
void AX_InputRead(u16 *joy1, u16 *joy2);
/* Result menu: 0=no action, 1=continue, 2=quit. Start with armed=selected=0. */
u8 AX_InputResult(u16 held,u16 pressed,u8 *armed,u8 *selected);

/* Kept public for host regression tests. raw_lo is the first 16-bit SNES word,
 * raw_hi is the mouse X/Y word. Gamepads should bypass this helper. */
u16 AX_InputTranslateMouse(u8 port, u16 raw_lo, u16 raw_hi);

#endif
