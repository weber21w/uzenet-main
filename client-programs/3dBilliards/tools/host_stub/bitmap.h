#ifndef POOL_BITMAP_HOST_H
#define POOL_BITMAP_HOST_H
#include <stdint.h>
typedef struct {u8 config;u8 data[96];} m74_mode4_vram_t;
extern u8 m74_config,m74_m4_bank;
extern u16 m74_m4_addr;
extern uintptr_t m74_paddr;
#define M74_CFG_ENABLE 1
#define M74_CFG_PAL_SRC_ROM 64
u8 SpiRamInit(void);
void SpiRamReadInto(u8,u16,void*,u16);
void SpiRamWriteFrom(u8,u16,void*,u16);
void SetUserPreVsyncCallback(void(*)(void));
#endif
