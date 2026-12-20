#ifndef UI_LOG_H
#define UI_LOG_H

#include "uzebox.h"
#include <avr/pgmspace.h>

void UiLogClear(const char* title);
void UiLogAdd(const char* s);
void UiLogClear_P(PGM_P title);
void UiLogAdd_P(PGM_P s);
void UiPrint(u8 x,u8 y,const char* s);
void UiPrint_P(u8 x,u8 y,PGM_P s);
void UiCopy_P(char* dst,u8 size,PGM_P s);
void UiClear(void);
void UiLogWait(void);

#define UI_FOOTER_Y ((u8)(SCREEN_TILES_V-2))
#define UI_PRINT(x,y,s) UiPrint_P((x),(y),PSTR(s))
#define UI_LOG_CLEAR(s) UiLogClear_P(PSTR(s))
#define UI_LOG_ADD(s) UiLogAdd_P(PSTR(s))

#endif
