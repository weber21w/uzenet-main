#include "SpiStore.h"
#include "WolfSpi.h"

void SpiStore_Init(void)
{
    /* WolfSpi_init() owns physical detection and is called before networking. */
}

uint8_t SpiStore_GetPageCount(void)
{
    return WolfSpi_getBankCount();
}

bool SpiStore_IsAvailable(void)
{
    return WolfSpi_getBankCount() != 0;
}

void SpiStore_Read(uint8_t page, uint16_t addr, void *dst, uint16_t len)
{
    WolfSpi_readEx(WOLF_SPI_USER_SECTION_NETWORK_READ, page, addr, dst, len);
}

void SpiStore_Write(uint8_t page, uint16_t addr, const void *src, uint16_t len)
{
    WolfSpi_writeEx(WOLF_SPI_USER_SECTION_NETWORK_WRITE, page, addr, src, len);
}
