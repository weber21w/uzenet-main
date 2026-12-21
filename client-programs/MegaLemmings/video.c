#include "Video.h"
#include "hud.h"
#ifndef BUMBLEBOTS_HOST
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
 * If set, it scans directly from SRAM without touching SPI. At frame end it
 * clears this byte; foreground then copies the immutable 96x64 framebuffer to
 * the SPI repeat buffer during post-active blanking. The high-resolution HUD is
 * scanned independently from a double-buffered 28x2 tilemap.
 */
/* Pass 45 moves the bitmap palette to SRAM so each level can install seven
 * optimized artwork colors while preserving fixed gameplay/UI colors. 16-byte
 * alignment guarantees index 0..15 never carries into ZH, allowing the renderer
 * to retain its old low-byte-only address calculation. */
u8 displayPalette[16] __attribute__((aligned(16))) = {
    0x00,0x49,0x4B,0x60,0x55,0x53,0xAD,0xFF,
    0x47,0x27,0x37,0x70,0xE9,0x9C,0x9F,0xB7
};

volatile uint8_t displayFrameReady;

/* Incremented by the assembly renderer only after a complete new SRAM frame has
 * actually reached the video output and SPI backing store. 60 is the practical
 * maximum in a one-second interval, so an 8-bit counter cannot overflow here. */
volatile uint8_t displayFramesPresented;

/* Temporary foreground SPI arbitration. When nonzero the full-frame assembly
 * renderer must not touch SPI at all; it scans the stable SRAM framebuffer
 * directly. Short foreground SPI phases assert this before they start work and
 * clear it afterward. If such work crosses an active field, that complete field
 * therefore repeats SRAM rather than contending for the shared SPI bus. */
volatile uint8_t displaySpiReserved;

/* Set when updateDisplay() publishes a new SRAM frame. The normal active
 * renderer displays that frame from SRAM while refreshing the SPI repeat buffer
 * in parallel, then clears this flag. If SPI is reserved, the no-SPI renderer
 * consumes the frame but deliberately leaves the flag set; foreground performs
 * the backing copy later, after the reserved field has retired. */
volatile uint8_t displayBackingDirty;

static volatile uint8_t measuredFps;
static uint8_t vsyncThisSecond;

#ifndef BUMBLEBOTS_HOST
/*
 * AVR-LTO range guard for the display backing copy.  Some older avr-binutils
 * relax a direct C call to SpiRamWriteFrom() into RCALL before final placement;
 * once the LTO startup section grows past +/-4 KiWords that leaves an
 * R_AVR_13_PCREL relocation which cannot reach spiram.o.  Keep the C-visible
 * target in .text.startup, next to its callers, then tail-jump with the full
 * address-range JMP.  Arguments already occupy the SpiRamWriteFrom ABI
 * registers, and its RET returns directly to our caller.
 */
static void displaySpiRamWriteRangeSafe(
    u8 bank __attribute__((unused)), u16 addr __attribute__((unused)),
    void *src __attribute__((unused)), u16 len __attribute__((unused)))
    __attribute__((naked, noinline, used, section(".text.startup")));
static void displaySpiRamWriteRangeSafe(
    u8 bank __attribute__((unused)), u16 addr __attribute__((unused)),
    void *src __attribute__((unused)), u16 len __attribute__((unused))) {
    __asm__ __volatile__("jmp SpiRamWriteFrom");
}

static void repairRetiredBacking(void) {
    /* displayFrameReady reaches zero only after the complete active renderer
     * has retired. If a reservation forced that renderer to avoid SPI, the
     * published SRAM image is still immutable here and can safely repair the
     * repeat buffer before the reservation is released. */
    if (displayBackingDirty && !displayFrameReady) {
        displaySpiRamWriteRangeSafe(DISPLAY_BUFFER_BANK, DISPLAY_BUFFER_ADDR,
                                    displayBuffer, DISPLAY_BYTES);
        displayBackingDirty = 0;
    }
}
#endif

void initializeDisplay(void) {
    HUD_Init();
    displayFrameReady = 0;
    displayFramesPresented = 0;
    displaySpiReserved = 0;
    displayBackingDirty = 0;
    measuredFps = 0;
    vsyncThisSecond = 0;
}

void updateDisplay(void) {
    HUD_Publish();
#ifndef BUMBLEBOTS_HOST
    /* Publishing freezes SRAM until the complete active frame has retired.
     * Normally scanout refreshes the SPI repeat buffer in parallel. A frame
     * forced through the no-SPI path leaves displayBackingDirty set so the
     * foreground can repair the repeat buffer before drawing again. */
    displayBackingDirty = 1;
    displayFrameReady = 1;
#endif
}

bool displayBufferAvailable(void) {
#ifndef BUMBLEBOTS_HOST
    return displayFrameReady == 0 && displayBackingDirty == 0;
#else
    return true;
#endif
}

void waitDisplayBufferAvailable(void) {
#ifndef BUMBLEBOTS_HOST
    /* The normal SRAM+SPI renderer clears both ownership flags at frame end,
     * so ordinary frames return here with no 3 KiB foreground copy at all.
     * displayBackingDirty remains set only when a SPI reservation forced the
     * complete active frame through the no-SPI renderer. Repair that exceptional
     * frame here while its SRAM image is still immutable. */
    while (displayFrameReady) { }
    if (displayBackingDirty) {
        /* This 3 KiB copy is itself a foreground SPI transaction. If real
         * hardware reaches active video before it finishes, the renderer must
         * not enter the SPI repeat path and collide with the write. Publish
         * the reservation first so any overlapping field repeats the stable
         * SRAM image instead. */
        displaySpiReserved = 1;
        displaySpiRamWriteRangeSafe(DISPLAY_BUFFER_BANK, DISPLAY_BUFFER_ADDR,
                                    displayBuffer, DISPLAY_BYTES);
        displayBackingDirty = 0;
        displaySpiReserved = 0;
    }
#endif
}

void displayFrameStartSpiBegin(void) {
#ifndef BUMBLEBOTS_HOST
    /* Called during foreground/post-active time, either immediately after
     * waitDisplayBufferAvailable() or after updateDisplay(). Publishing the
     * reservation before foreground SPI work is sufficient: if that work runs
     * into the next active region, the renderer latches this flag and scans the
     * stable SRAM framebuffer instead of touching SPI RAM. */
    displaySpiReserved = 1;
#endif
}

void displayFrameStartSpiEnd(void) {
#ifndef BUMBLEBOTS_HOST
    /* If post-publish work crossed active video, the reserved no-SPI renderer
     * has already retired the new SRAM frame and left its backing dirty. Repair
     * it now, still under reservation and immediately after active, rather than
     * carrying a 3 KiB copy into the next field's drawing budget. */
    repairRetiredBacking();
    displaySpiReserved = 0;
#endif
}

void displayReserveSpi(void) {
#ifndef BUMBLEBOTS_HOST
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
#ifndef BUMBLEBOTS_HOST
    /* A long SD/SPI operation normally spans at least one active field. If that
     * field consumed a published SRAM frame without touching SPI, synchronize
     * the repeat buffer before making it visible again. */
    repairRetiredBacking();
    displaySpiReserved = 0;
#endif
}

void displayWaitNextVsync(void) {
#ifndef BUMBLEBOTS_HOST
    uint16_t v = GetVsyncCounter();
    while (GetVsyncCounter() == v) { }
#endif
}

void displayVsyncTick(void) {
#ifndef BUMBLEBOTS_HOST
    if (++vsyncThisSecond >= 60) {
        vsyncThisSecond = 0;
        measuredFps = displayFramesPresented;
        displayFramesPresented = 0;
    }
#endif
}

uint8_t displayFps(void) {
#ifndef BUMBLEBOTS_HOST
    return measuredFps;
#else
    return 0;
#endif
}
