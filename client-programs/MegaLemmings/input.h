#ifndef MEGALEMMINGS_INPUT_H
#define MEGALEMMINGS_INPUT_H

#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
#else
#include <uzebox.h>
#endif

typedef struct InputState {
    u16 held;
    u16 pressed;
    /* Shared on-screen cursor position. Mouse deltas update it directly and
     * Input_updateCursor() also applies joypad D-pad motion, even when both
     * devices are connected. */
    s8 mouseX;
    s8 mouseY;
    s8 mouseDX;
    s8 mouseDY;
    /* Only two mouse buttons and one presence flag are needed. The joypad
     * cursor acceleration counter saturates above its 36-field fast threshold,
     * so six bits are sufficient. Packing these saves two SRAM bytes. */
    u8 mouseHeld:2;
    u8 mousePressed:2;
    u8 mouseFlags:1;
    u8 reservedInput0:3;
    u8 joyCursorHeldFields:6;
    u8 reservedInput1:2;
} InputState;
typedef char UzelemInputStateSizeCheck[(sizeof(InputState)==10u)?1:-1];

extern InputState input;

enum {
    INPUT_LEFT   = 0x0001,
    INPUT_RIGHT  = 0x0002,
    INPUT_UP     = 0x0004,
    INPUT_DOWN   = 0x0008,
    INPUT_A      = 0x0010,
    INPUT_B      = 0x0020,
    INPUT_START  = 0x0040,
    INPUT_SELECT = 0x0080,
    INPUT_Y      = 0x0100,
    INPUT_L      = 0x0200,
    INPUT_R      = 0x0400,
    INPUT_X      = 0x0800
};

enum {
    MOUSE_BUTTON_LEFT  = 0x01,
    MOUSE_BUTTON_RIGHT = 0x02
};

void Input_reset(void);
void Input_update(void);
void Input_updateCursor(void);
void Input_centerCursor(void);
void Input_consumePressed(void);

static inline bool Input_held(u16 b){ return (input.held & b)!=0; }
static inline bool Input_pressed(u16 b){ return (input.pressed & b)!=0; }
bool Input_hasMouse(void);
s8 Input_mouseX(void);
s8 Input_mouseY(void);
s8 Input_mouseDX(void);
s8 Input_mouseDY(void);
bool Input_mouseLeftPressed(void);
bool Input_mouseLeftHeld(void);
bool Input_mouseRightPressed(void);
bool Input_mouseRightHeld(void);
bool Input_mouseMenuChordPressed(void);
bool Input_mouseCursorVisible(void);

/* Device-independent pointer API used by the game. */
s8 Input_cursorX(void);
s8 Input_cursorY(void);
bool Input_cursorVisible(void);
bool Input_primaryPressed(void);

#endif
