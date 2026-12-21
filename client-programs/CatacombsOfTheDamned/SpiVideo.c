#include "SpiVideo.h"
#include "SpiStore.h"
#include <spiram.h>
#if WITH_SPI_VIDEO
void SpiVideo_Init(void){
    uint16_t offset;
    uint8_t zero[16] = {0};
    if(!SpiStore_IsAvailable()) return;
    // Page zero: music below 0x8000, two 1 KiB video frames at 0x8000/8400.
    for(offset = 0x8000; offset < 0x8800; offset += sizeof(zero))
        SpiRamWriteFrom(0, offset, zero, sizeof(zero));
    vm23_spi_ready = 1;
}
#endif
