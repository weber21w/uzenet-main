#ifndef CONSOLE_HISTORY_H
#define CONSOLE_HISTORY_H
#include "uzebox.h"
u8 ConsoleHistoryInit(void);
void ConsoleHistoryPut(u8 c);
void ConsoleHistoryScroll(s16 lines,u8 bottom);
void ConsoleHistoryLive(void);
void ConsoleHistoryRender(u8 bottom);
#endif
