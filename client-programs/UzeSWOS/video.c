#include "Video.h"
#include "hud.h"
#ifndef UZESWOS_HOST
#include <spiram.h>
#include <uzebox.h>
#endif

/*
 * displayFrameReady is the ownership handshake for the one AVR framebuffer:
 *
 *   0: foreground/game code owns displayBuffer and may draw into it.
 *   1: displayBuffer contains a completed immutable frame. The video-mode
 *      renderer owns it until the complete 144-scanline active region has been emitted.
 *
 * The assembly renderer latches this byte once when it takes over the frame.
 * If set and SPI is not reserved, it scans the new image from SRAM while
 * simultaneously refreshing the SPI repeat framebuffer. At frame end it clears
 * this byte. The high-resolution HUD is scanned independently from a
 * double-buffered 28x2 tilemap.
 */
volatile uint8_t displayFrameReady;

/* Incremented by the assembly renderer only after a complete new SRAM frame has
 * actually reached the video output and SPI backing store. 60 is the practical
 * maximum in a one-second interval, so an 8-bit counter cannot overflow here. */
volatile uint8_t displayFramesPresented;

/* Temporary foreground SPI-build arbitration. When nonzero the full-frame
 * assembly renderer must not touch SPI at all; it scans the stable SRAM
 * framebuffer directly. This is never left asserted during normal frame
 * rendering, while foreground is using the shared SPI bus. */
volatile uint8_t displaySpiReserved;

static volatile uint8_t measuredFps;
static uint8_t vsyncThisSecond;

void initializeDisplay(void) {
    HUD_Init();
    displayFrameReady = 0;
    displayFramesPresented = 0;
    displaySpiReserved = 0;
    measuredFps = 0;
    vsyncThisSecond = 0;
}

void updateDisplay(void) {
    HUD_Publish();
#ifndef UZESWOS_HOST
    /* Publish only after all foreground SPI work has ended. The hardware-tested
     * SRAM renderer displays this frame and refreshes the SPI repeat buffer in
     * the same active pass. */
    displayFrameReady = 1;
#endif
}

bool displayBufferAvailable(void) {
#ifndef UZESWOS_HOST
    return displayFrameReady == 0;
#else
    return true;
#endif
}

void waitDisplayBufferAvailable(void) {
#ifndef UZESWOS_HOST
    /* A ready frame is consumed by the full-frame renderer. Foreground cannot
     * execute while that renderer owns the active scanlines, so returning from
     * this wait is sufficient before claiming SPI for the next build phase. */
    while (displayFrameReady) { }
#endif
}

void displayFrameStartSpiBegin(void) {
#ifndef UZESWOS_HOST
    /* Publish ownership before the first foreground SPI instruction. If a new
     * video field starts while foreground still owns SPI, the renderer latches
     * this flag and uses its established SRAM/no-SPI path for that field. */
    displaySpiReserved = 1;
#endif
}

void displayFrameStartSpiEnd(void) {
#ifndef UZESWOS_HOST
    displaySpiReserved = 0;
#endif
}

void displayReserveSpi(void) {
#ifndef UZESWOS_HOST
    if (displaySpiReserved) return;
    /* Publish the reservation first, then allow one complete video field to
     * retire any renderer which may already have latched the old value. Waiting
     * for two real VSYNC edges is intentionally conservative and occurs only
     * for long one-time SPI-RAM builds. Once this returns, subsequent full-frame
     * renderers use the SRAM/no-SPI path and foreground may keep using SPI RAM. */
    displaySpiReserved = 1;
    uint16_t v = GetVsyncCounter();
    while (GetVsyncCounter() == v) { }
    v = GetVsyncCounter();
    while (GetVsyncCounter() == v) { }
#endif
}

void displayReleaseSpi(void) {
#ifndef UZESWOS_HOST
    /* Once released, repeat fields come from the stable SPI front buffer again.
     * Foreground may then rebuild displayBuffer without tearing; updateDisplay()
     * publishes the finished SRAM frame for one direct scanout/backing refresh. */
    displaySpiReserved = 0;
#endif
}

void displayWaitNextVsync(void) {
#ifndef UZESWOS_HOST
    uint16_t v = GetVsyncCounter();
    while (GetVsyncCounter() == v) { }
#endif
}


void displayVsyncTick(void) {
#ifndef UZESWOS_HOST
    if (++vsyncThisSecond >= 60) {
        vsyncThisSecond = 0;
        measuredFps = displayFramesPresented;
        displayFramesPresented = 0;
    }
#endif
}

uint8_t displayFps(void) {
#ifndef UZESWOS_HOST
    return measuredFps;
#else
    return 0;
#endif
}
