/*
 * videoMode22.h
 *
 * Video Mode 22: Horizontal 1bpp Arduboy-style API
 *
 * 128x64, 1bpp, horizontal byte layout
 * 16 bytes per row, 1024 bytes total
 *
 * Double buffer model:
 *	sBuffer[1024]        (C draw buffer)
 *	front_buffer[1024]   (displayed buffer, internal to ASM)
 *
 * Layout:
 *	byte index = (y * 16) + (x >> 3)
 *	bit mask   = 0x80 >> (x & 7)
 *
 * Color semantics (Arduboy2-style):
 *	0 = BLACK  (clear)
 *	1 = WHITE  (set)
 *	2 = INVERT (toggle)
 */

#ifndef VIDEOMODE22_H
#define VIDEOMODE22_H

#include <uzebox.h>


/* ------------------------------------------------------------------------- */
/* Mode constants */
/* ------------------------------------------------------------------------- */

#define VM22_WIDTH			128
#define VM22_HEIGHT			64
#ifndef VM22_STRIDE
#define VM22_STRIDE			(VM22_WIDTH / 8)	/* 16 */
#endif
#ifndef VM22_BUFFER_SIZE
#define VM22_BUFFER_SIZE	(VM22_STRIDE * VM22_HEIGHT)	/* 1024 */
#endif

/* Arduboy-style colors */
#ifndef BLACK
#define BLACK	0
#endif
#ifndef WHITE
#define WHITE	1
#endif
#ifndef INVERT
#define INVERT	2
#endif

/* ------------------------------------------------------------------------- */
/* Framebuffer (draw buffer) */
/* ------------------------------------------------------------------------- */

/* C-side draw buffer. Display() copies this into the internal front buffer. */
extern u8 sBuffer[VM22_BUFFER_SIZE];
#define VM22_TEXT_COLS 39
#define VM22_TEXT_ROWS 6
extern u8 vm22_text[VM22_TEXT_COLS * VM22_TEXT_ROWS + 1];
/* MgTextCommit() adds occupied character rows to active scanout. */

/* ------------------------------------------------------------------------- */
/* Core display control */
/* ------------------------------------------------------------------------- */

void Display(void);
void ArduboyDisplay(void);

void ClearVram(void);
void ArduboyClear(void);

/* Clears only the internal displayed buffer (front buffer). */
void ClearDisplayBuffer(void);

/* Palette for scanout: fg used when bit=1, bg used when bit=0. */
void SetPalette(u8 fg, u8 bg);

/* Optional invert flag (scanout-time; current scanout path may ignore). */
void SetInvert(u8 enabled);

/* ------------------------------------------------------------------------- */
/* Cursor + text */
/* ------------------------------------------------------------------------- */

void ArduboySetCursor(s16 x, s16 y);

/* Return cursor x/y as s16 in r25:r24 from ASM; C prototypes: */
s16 ArduboyGetCursorX(void);
s16 ArduboyGetCursorY(void);

/* Arduboy-style text color/background controls (for ports using setTextColor). */
void ArduboySetTextColor(u8 color);			/* BLACK/WHITE/INVERT */
void ArduboySetTextBackground(u8 color);		/* BLACK/WHITE/INVERT */

/* Print helpers */
void ArduboyPrint(const char* text);
void ArduboyPrintU8(u8 value);
void ArduboyPrintU16(u16 value);

/* Single-character output (like arduboy.write('L')). Returns 1. */
u8 ArduboyWrite(u8 ch);

/* ------------------------------------------------------------------------- */
/* Drawing primitives */
/* ------------------------------------------------------------------------- */

/* Pixel */
void DrawPixel(s16 x, s16 y, u8 color);
void ArduboyDrawPixel(s16 x, s16 y, u8 color);

/* Fast lines (simple implementations call DrawPixel repeatedly) */
void DrawFastHLine(s16 x, s16 y, u8 w, u8 color);
void ArduboyDrawFastHLine(s16 x, s16 y, u8 w, u8 color);

void DrawFastVLine(s16 x, s16 y, u8 h, u8 color);
void ArduboyDrawFastVLine(s16 x, s16 y, u8 h, u8 color);

/*
 * Bitmaps:
 * IMPORTANT: In this mode, ArduboyDrawBitmap expects a *horizontal row-major*
 * 1bpp bitmap (stride = (w+7)>>3), stored in PROGMEM, transparent (0 bits skip).
 */
void DrawBitmap(s16 x, s16 y, const u8* bmp, u8 w, u8 h, u8 color);
void ArduboyDrawBitmap(s16 x, s16 y, const u8* bmp, u8 w, u8 h, u8 color);

/* Opaque overwrite bitmap (horizontal row-major), stored in PROGMEM. */
void DrawOverwriteRaw(s16 x, s16 y, const u8* bmp, u8 w, u8 h);

/*
 * Sprites:
 * Format matches Arduboy Sprites class header:
 *  [w][h][frame0...]
 * but frame data must be horizontal row-major for this mode.
 */
void SpritesDrawOverwrite(s16 x, s16 y, const u8* spr, u8 frame);

/*
 * Plus-mask sprites:
 *  [w][h][frame0 rows: img0,mask0,img1,mask1,...]
 * horizontal row-major, PROGMEM.
 */
void SpritesDrawPlusMask(s16 x, s16 y, const u8* spr, u8 frame);

/* Shapes */
void ArduboyFillRect(s16 x, s16 y, u8 w, u8 h, u8 color);
void ArduboyDrawRect(s16 x, s16 y, u8 w, u8 h, u8 color);

void ArduboyDrawLine(s16 x0, s16 y0, s16 x1, s16 y1, u8 color);

void ArduboyDrawCircle(s16 x, s16 y, u8 r, u8 color);
void ArduboyFillCircle(s16 x, s16 y, u8 r, u8 color);

#endif /* VIDEOMODE22_H */