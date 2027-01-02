#ifndef WARLORDS_CONTROLS_H
#define WARLORDS_CONTROLS_H
#include <stdint.h>
#define WL_SHIELD_SPEED 4
#define WL_CONTACT_GRACE 2
#define WL_CONTACT_SLOP 2
/* Mouse axes retain sign/magnitude resolution; both devices share one speed
 * limit. Deltas are consumed once, rather than once per network poll. */
void Controls_Init(void);
void Controls_Vsync(void);
uint16_t Controls_Menu(void);
uint8_t Controls_Mouse(uint8_t port);
int8_t Controls_Move(uint8_t port,uint8_t horizontal);
uint8_t Controls_Buttons(uint8_t port);
void Controls_Decode(uint8_t port,uint16_t buttons,uint16_t extended);
int8_t Controls_Clamp(int16_t delta);
uint8_t Controls_Reachable(uint8_t previous,uint8_t current,uint16_t elapsed);
#endif
