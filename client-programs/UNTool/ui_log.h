#ifndef UI_LOG_H
#define UI_LOG_H

#include "uzebox.h"
#include "ui_layout.h"
#include <avr/pgmspace.h>

void UiLogClear(const char* title);
void UiLogAdd(const char* s);
void UiLogClear_P(PGM_P title);
void UiLogAdd_P(PGM_P s);
void UiPrint(u8 x,u8 y,const char* s);
void UiPrint_P(u8 x,u8 y,PGM_P s);
void UiCopy_P(char* dst,u8 size,PGM_P s);
#define UI_SELECTION_LEFT 4
#define UI_SELECTION_RIGHT (78-UI_EFFECTIVE_SHIFT)
#define UI_SELECTION_TEXT 6
void UiSelection(u8 row,u8 selected);
void UiClear(void);
void UiClearRow(u8 row);
/* ASCII frame, clipped to the calibrated viewport; caller clears once. */
void UiFrame_P(PGM_P title,u8 bottom);
void UiPairQr(u16 address);
void UiLogWait(void);
void UiLogDismiss(void); /* User chose Back: skip the next UiLogWait. */
u8 UiInProgress(void);
void UiProgressBegin(void);
void UiProgressUpdate(const char* text);
void UiProgressUpdateCount(const char* text,u16 current,u16 total);
void UiProgressEnd(void);
void UiProgressStats(u16 kib,u16 total_kib);
/* 1024 writable bytes in hidden VRAM, valid only between Begin and End.
 * Caller must finish all use before End; never retain this pointer. */
u8* UiProgressWorkspace(void);

#define UI_FOOTER_Y ((u8)(SCREEN_TILES_V-2))
#define UI_PRINT(x,y,s) UiPrint_P((x),(y),PSTR(s))
#define UI_LOG_CLEAR(s) UiLogClear_P(PSTR(s))
#define UI_LOG_ADD(s) UiLogAdd_P(PSTR(s))

/* Mode 80 needs its tile tables 512-byte aligned. The linker puts all C code
 * before them except named .text.* sections, which follow them. Moving a few
 * small functions there can keep the code before the tables under a 512-byte
 * boundary, saving the padding. Use only in code one tool links (ENROLL):
 * in a tool whose tables do not move, it costs the function's size. */
#ifdef __AVR__
#define AFTER_M80_TABLES __attribute__((noinline,section(".text.after_m80")))
#else
#define AFTER_M80_TABLES __attribute__((noinline))
#endif
#endif
