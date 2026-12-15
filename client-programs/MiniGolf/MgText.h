#ifndef MG_TEXT_H
#define MG_TEXT_H
#include <uzebox.h>
#define MG_TEXT_COLS 39
#define MG_TEXT_ROWS 6
extern u8 vm22_text[MG_TEXT_COLS * MG_TEXT_ROWS + 1];
void MgTextClear(u8 first,u8 count);
u8 MgTextPut(u8 row,u8 col,const char *text);
u8 MgTextPutP(u8 row,u8 col,const char *text);
u8 MgTextNumber(u8 row,u8 col,u16 value);
void MgTextCommit(void);
#endif
