#ifndef CATACOMBS_SPI_VIDEO_H
#define CATACOMBS_SPI_VIDEO_H
#include "Defines.h"
#if WITH_SPI_VIDEO
extern volatile uint8_t vm23_spi_epoch, vm23_spi_ready, vm23_spi_pending;
void SpiVideo_Init(void);
#else
#define SpiVideo_Init() ((void)0)
#endif
#endif
