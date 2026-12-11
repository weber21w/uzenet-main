#ifndef DOOM_SPI_H
#define DOOM_SPI_H
#include <stdint.h>
void DoomWaitHsyncWindow(uint16_t need);
uint8_t DoomSpiReadU8(uint8_t bank,uint16_t addr);
uint16_t DoomSpiReadU16(uint8_t bank,uint16_t addr);
void DoomSpiReadInto(uint8_t bank,uint16_t addr,void *dst,uint16_t len);
void DoomSpiWriteU8(uint8_t bank,uint16_t addr,uint8_t value);
void DoomSpiWriteU16(uint8_t bank,uint16_t addr,uint16_t value);
void DoomSpiWriteFrom(uint8_t bank,uint16_t addr,void *src,uint16_t len);
void DoomSpiSeqReadStart(uint8_t bank,uint16_t addr);
uint8_t DoomSpiSeqReadU8(void);
void DoomSpiSeqReadEnd(void);
#ifndef DOOM_SPI_NATIVE
/* Redirect foreground accesses only; the stock assembly size probe runs with
 * audio disabled and the scanline mixer retains its exact SPI instruction ABI. */
#define SpiRamReadU8 DoomSpiReadU8
#define SpiRamReadU16 DoomSpiReadU16
#define SpiRamReadInto DoomSpiReadInto
#define SpiRamWriteU8 DoomSpiWriteU8
#define SpiRamWriteU16 DoomSpiWriteU16
#define SpiRamWriteFrom DoomSpiWriteFrom
#define SpiRamSeqReadStart DoomSpiSeqReadStart
#define SpiRamSeqReadU8 DoomSpiSeqReadU8
#define SpiRamSeqReadEnd DoomSpiSeqReadEnd
#endif
#endif
