#ifndef BA_INPUT_DEVICE_H
#define BA_INPUT_DEVICE_H

#include <uzebox.h>

#ifndef BA_ENABLE_MOUSE
#define BA_ENABLE_MOUSE 1
#endif

/* Use the same kernel definitions UzeVBP was built against.  The fallbacks
 * keep host tests self-contained; the AVR build takes the values from the
 * Uzebox kernel. */
#ifndef MOUSE_SIGNATURE
#define MOUSE_SIGNATURE 0x8000u
#endif
#ifndef BTN_MOUSE_LEFT
#define BTN_MOUSE_LEFT 0x0100u
#endif
#ifndef BTN_MOUSE_RIGHT
#define BTN_MOUSE_RIGHT 0x0200u
#endif
#define BA_MOUSE_SIGNATURE ((u16)MOUSE_SIGNATURE)
#define BA_MOUSE_LEFT_RAW  ((u16)BTN_MOUSE_LEFT)
#define BA_MOUSE_RIGHT_RAW ((u16)BTN_MOUSE_RIGHT)

/* The mouse is a relative device but Block Attack has a logical grid cursor.
 * Accumulate small motion until one cell is crossed.  Mouse direction output
 * is emitted as ordinary one-frame joypad pulses, so replay/netplay packets do
 * not need any mouse-specific representation. */
#ifndef BA_MOUSE_COUNTS_PER_CELL
#define BA_MOUSE_COUNTS_PER_CELL 8
#endif

void BA_InputDeviceInit(void);
void BA_InputDevicePoll(void);
void BA_InputDeviceResetMotion(void);
u16 BA_InputDeviceButtons(u8 port);
u8 BA_InputDeviceIsMouse(u8 port);

#ifndef __AVR__
/* Host-only injection used by regression tests.  BA_InputDevicePoll() consumes
 * these values using the same translation path as the hardware reader. */
void BA_InputDeviceTestSetRaw(u16 p1_lo, u16 p1_hi, u16 p2_lo, u16 p2_hi);
#endif

#endif
