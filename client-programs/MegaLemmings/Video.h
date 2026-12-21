#ifndef MEGALEMMINGS_VIDEO_H
#define MEGALEMMINGS_VIDEO_H

#include <stdbool.h>
#include "framebuffer.h"
#include "videoModeBumble/videoModeConfig.h"

void initializeDisplay(void);
void updateDisplay(void);
bool displayBufferAvailable(void);
void waitDisplayBufferAvailable(void);
/* Fast SPI ownership handoff for short foreground phases during post-active
 * time. It is valid immediately after waitDisplayBufferAvailable() or after a
 * new frame has been published with updateDisplay(). Unlike displayReserveSpi(),
 * it does not wait for two VSYNCs; any subsequent renderer that overlaps the
 * foreground phase latches the reservation and uses the SRAM/no-SPI path. */
void displayFrameStartSpiBegin(void);
void displayFrameStartSpiEnd(void);
void displayReserveSpi(void);
void displayReleaseSpi(void);
void displayWaitNextVsync(void);
void displayVsyncTick(void);
u8 displayFps(void);

extern volatile u8 displayFrameReady;
extern volatile u8 displayFramesPresented;
extern volatile u8 displaySpiReserved;
extern volatile u8 displayBackingDirty;
/* 16-byte aligned SRAM palette used directly by the cycle-counted bitmap renderer. */
extern u8 displayPalette[16];

#endif
