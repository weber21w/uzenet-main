#pragma once

/*
 * UNOS display geometry ABI.
 *
 * Included by both C and assembler-preprocessed kernel sources. Keep this
 * shared portion strictly preprocessor-only.
 *
 * UZEOS_BPP=1: 376x160, 47 bytes/row, four clocks/pixel.
 * UZEOS_BPP=2: 248x160, 62 bytes/row, six clocks/pixel.
 * Both profiles retain 160 active rows, the 1820-clock line and UART porch.
 */
#ifndef UZEOS_BPP
#define UZEOS_BPP 1
#endif
#ifndef UZEOS_COLOR5
#define UZEOS_COLOR5 0
#endif
#if UZEOS_BPP == 2 && UZEOS_COLOR5
#define UZEOS_SCREEN_W          288
#define UZEOS_FB_STRIDE          72
#define UZEOS_FB_VISIBLE_BYTES   72
#define UZEOS_PIXEL_CYCLES        5
#define UZEOS_PIXELS_PER_BYTE     4
#ifndef UZEOS_SCREEN_H
#define UZEOS_SCREEN_H          216
#endif
#ifndef UZEOS_TASKBAR_H
#define UZEOS_TASKBAR_H          16
#endif
#define UZEOS_TASKBAR_Y         (UZEOS_SCREEN_H - UZEOS_TASKBAR_H)
#elif UZEOS_BPP == 2
#define UZEOS_SCREEN_W          248
#define UZEOS_FB_STRIDE          62
#define UZEOS_FB_VISIBLE_BYTES   62
#define UZEOS_PIXEL_CYCLES        6
#define UZEOS_PIXELS_PER_BYTE     4
#define UZEOS_SCREEN_H          160
#else
#if UZEOS_BPP != 1
#error UZEOS_BPP must be 1 or 2
#endif
#define UZEOS_SCREEN_W          376
#define UZEOS_FB_STRIDE          47
#define UZEOS_FB_VISIBLE_BYTES   47
#define UZEOS_PIXEL_CYCLES        4
#define UZEOS_PIXELS_PER_BYTE     8
#define UZEOS_SCREEN_H          160
#endif
#define UZEOS_FB_SIZE           (UZEOS_FB_STRIDE * UZEOS_SCREEN_H)
#define UZEOS_FB_BANK             0
#define UZEOS_FB_ADDR        0x0000

/* Falling HSync edge -> first visible pixel:
 *   hsync_pulse/update_sound wrapper = 183 clocks
 *   explicit back-porch padding      = 88 clocks
 *   total                            = 271 clocks ~= 9.46 us
 * HSync rises at clock 136, leaving 135 clocks ~= 4.71 us back porch.
 * The 1bpp raster consumes 1504 clocks, ending at clock 1775 and leaving
 * 45 clocks ~= 1.57 us before the next HSync falling edge.
 * 2bpp consumes 1488 clocks and adds 16 clocks to the line tail.
 * The actual first PORTC sample is at falling-edge clock 274 in the emulator;
 * pixel values last six clocks, with black written at clock 1762. */
#define UZEOS_PREPIXEL_PAD       88
