#include "SpiStore.h"
#include <spiram.h>
#include "SpiVideo.h"

#ifndef SPISTORE_DETECT_MAX_PAGES
#define SPISTORE_DETECT_MAX_PAGES 16
#endif

#ifndef SPISTORE_DETECT_ADDR
#define SPISTORE_DETECT_ADDR 0xff00
#endif

static uint8_t SpiStore_pageCount;

static uint8_t SpiStore_Marker(uint8_t page){
	return (uint8_t)(0x5a ^ (page * 0x29));
}

void SpiStore_Read(uint8_t page, uint16_t addr, void *dst, uint16_t len){
#if WITH_SPI_VIDEO
	uint8_t epoch;
	do{
		epoch = vm23_spi_epoch;
		SpiRamReadInto(page, addr, dst, len);
	}while(epoch != vm23_spi_epoch);
#else
	SpiRamReadInto(page, addr, dst, len);
#endif
}

void SpiStore_Write(uint8_t page, uint16_t addr, const void *src, uint16_t len){
#if WITH_SPI_VIDEO
	uint8_t epoch;
	do{
		epoch = vm23_spi_epoch;
		SpiRamWriteFrom(page, addr, (void *)src, len);
	}while(epoch != vm23_spi_epoch);
#else
	SpiRamWriteFrom(page, addr, (void *)src, len);
#endif
}

#if WITH_SPI_VIDEO
static uint8_t SpiStore_writePage;
static uint16_t SpiStore_writeAddr;
#endif

void SpiStore_SeqWriteStart(uint8_t page, uint16_t addr){
#if WITH_SPI_VIDEO
	SpiStore_writePage = page;
	SpiStore_writeAddr = addr;
#else
	SpiRamSeqWriteStart(page, addr);
#endif
}

void SpiStore_SeqWrite(const void *src, uint16_t len){
#if WITH_SPI_VIDEO
	SpiStore_Write(SpiStore_writePage, SpiStore_writeAddr, src, len);
	SpiStore_writeAddr += len;
#else
	SpiRamSeqWriteFrom((void *)src, len);
#endif
}

void SpiStore_SeqWriteEnd(void){
#if !WITH_SPI_VIDEO
	SpiRamSeqWriteEnd();
#endif
}

static bool SpiStore_PageResponds(uint8_t page){
	uint8_t oldValue;
	uint8_t marker;
	uint8_t readBack;

	SpiStore_Read(page, SPISTORE_DETECT_ADDR, &oldValue, 1);
	marker = SpiStore_Marker(page);
	SpiStore_Write(page, SPISTORE_DETECT_ADDR, &marker, 1);
	SpiStore_Read(page, SPISTORE_DETECT_ADDR, &readBack, 1);
	SpiStore_Write(page, SPISTORE_DETECT_ADDR, &oldValue, 1);

	return readBack == marker;
}

static bool SpiStore_PageIsDistinctFromZero(uint8_t page){
	uint8_t old0;
	uint8_t oldPage;
	uint8_t marker0;
	uint8_t markerPage;
	uint8_t read0;
	uint8_t readPage;
	bool distinct;

	SpiStore_Read(0, SPISTORE_DETECT_ADDR, &old0, 1);
	SpiStore_Read(page, SPISTORE_DETECT_ADDR, &oldPage, 1);

	marker0 = 0xa5;
	markerPage = SpiStore_Marker(page);
	if(markerPage == marker0)
		markerPage ^= 0x3c;

	SpiStore_Write(0, SPISTORE_DETECT_ADDR, &marker0, 1);
	SpiStore_Write(page, SPISTORE_DETECT_ADDR, &markerPage, 1);

	SpiStore_Read(0, SPISTORE_DETECT_ADDR, &read0, 1);
	SpiStore_Read(page, SPISTORE_DETECT_ADDR, &readPage, 1);

	distinct = read0 == marker0 && readPage == markerPage;

	if(distinct){
		SpiStore_Write(page, SPISTORE_DETECT_ADDR, &oldPage, 1);
		SpiStore_Write(0, SPISTORE_DETECT_ADDR, &old0, 1);
	}else{
		// If this page aliases page 0, this restores both.
		SpiStore_Write(0, SPISTORE_DETECT_ADDR, &old0, 1);
	}

	return distinct;
}

void SpiStore_Init(void){
	uint8_t page;

	SpiStore_pageCount = 0;
	SpiRamInit();

	if(!SpiStore_PageResponds(0))
		return;

	SpiStore_pageCount = 1;

	for(page = 1; page < SPISTORE_DETECT_MAX_PAGES; page++){
		if(!SpiStore_PageIsDistinctFromZero(page))
			break;
		SpiStore_pageCount++;
	}
}

uint8_t SpiStore_GetPageCount(void){
	return SpiStore_pageCount;
}

bool SpiStore_IsAvailable(void){
	return SpiStore_pageCount != 0;
}
