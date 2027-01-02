#include <uzebox.h>
u8 SpiRamInit(void);
void SpiRamWriteFrom(u8,u16,void*,u16);void SpiRamReadInto(u8,u16,void*,u16);
u16 SpiRamReadU16(u8,u16);

void SpiRamWriteU16(u8,u16,u16);

u8 SpiRamReadU8(u8,u16);

void SpiRamWriteU8(u8,u16,u8);
