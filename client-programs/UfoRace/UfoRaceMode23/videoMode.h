/* Public C interface used by UFO Race's local Video Mode 23. */
#pragma once

extern u8 sBuffer[1024];

void Display(void);
void ArduboyDisplay(void);
void ClearVram(void);
void ArduboyClear(void);
void ClearDisplayBuffer(void);
void SetPalette(u8 foregroundColor,u8 backgroundColor);
void SetInvert(u8 enabled);
