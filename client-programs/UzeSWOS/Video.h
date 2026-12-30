#ifndef UZESWOS_VIDEO_H
#define UZESWOS_VIDEO_H

#include <stdbool.h>
#include "framebuffer.h"
#include "videoModeBumble/videoModeConfig.h"

void initializeDisplay(void);
void updateDisplay(void);
bool displayBufferAvailable(void);
void waitDisplayBufferAvailable(void);
/* Fast SPI ownership handoff for code running immediately after
 * waitDisplayBufferAvailable(). Unlike displayReserveSpi(), this does not wait
 * for two VSYNCs because the active renderer has already retired. */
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

#endif
