#ifndef ROM_SOURCE_H
#define ROM_SOURCE_H
#include <uzebox.h>
extern u8 https_source;
u8 Https_Init(void);
u8 Https_Send(const void *data,u8 len);
void Https_Tick(void);
u8 Https_Idle(void);
void Source_Error(const char *message);
void Source_Frame(const void *data,u8 len);
#endif
