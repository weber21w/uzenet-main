#ifndef SPI_FLASH_H
#define SPI_FLASH_H
#include "at_custom.h"
typedef enum { SPI_FLASH_RESULT_OK=0, SPI_FLASH_RESULT_ERR=1 } SpiFlashOpResult;
SpiFlashOpResult spi_flash_read(uint32 addr,uint32* dst,uint32 size);
SpiFlashOpResult spi_flash_write(uint32 addr,uint32* src,uint32 size);
SpiFlashOpResult spi_flash_erase_sector(uint16 sec);
#endif
