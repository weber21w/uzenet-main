#include "console_history.h"
static u8 history_ram[65536];
u8 SpiRamInit(void){return 1;}
void SpiRamWriteFrom(u8 b,u16 a,void* p,u16 n){assert(!b);memcpy(history_ram+a,p,n);}
void SpiRamReadInto(u8 b,u16 a,void* p,u16 n){assert(!b);memcpy(p,history_ram+a,n);}
void SpiRamWriteU8(u8 b,u16 a,u8 c){assert(!b);history_ram[a]=c;}
