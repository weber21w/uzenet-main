#pragma once
#include <stdint.h>

/* UNOS owns the physical SPI bus. Applications and the VM never call spiram.s
 * directly. The ISR raises video_request three normal scanlines before active
 * framebuffer scanout; foreground transfers must close/yield before then. */
#define UOS_SPI_CHUNK_BYTES 64u
#define UOS_SPI_ATOMIC_MAX  144u

typedef struct {
    uint8_t bank;
    uint16_t addr;
    uint8_t open;
    uint8_t chunk_left;
} UosSpiSeqReader;

typedef struct {
    uint8_t bank;
    uint16_t addr;
    uint8_t open;
    uint8_t chunk_left;
} UosSpiSeqWriter;

extern volatile uint8_t uos_spi_video_request;
extern volatile uint8_t uos_spi_video_active;
extern volatile uint8_t uos_spi_busy;
extern volatile uint8_t uos_spi_faults;
extern volatile uint16_t uos_spi_transactions;
extern volatile uint16_t uos_spi_yields;

void UosSpiInit(void);
uint8_t UosSpiCanStart(void);
void UosSpiWaitSafe(void);
uint8_t UosSpiTryRead(uint8_t bank,uint16_t addr,void *dst,uint16_t len);
uint8_t UosSpiTryWrite(uint8_t bank,uint16_t addr,const void *src,uint16_t len);
void UosSpiRead(uint8_t bank,uint16_t addr,void *dst,uint16_t len);
void UosSpiWrite(uint8_t bank,uint16_t addr,const void *src,uint16_t len);

void UosSpiSeqReaderInit(UosSpiSeqReader *r,uint8_t bank,uint16_t addr);
uint8_t UosSpiSeqReaderU8(UosSpiSeqReader *r);
void UosSpiSeqReaderEnd(UosSpiSeqReader *r);
void UosSpiSeqWriterInit(UosSpiSeqWriter *w,uint8_t bank,uint16_t addr);
void UosSpiSeqWriterBytes(UosSpiSeqWriter *w,const uint8_t *src,uint16_t len);
void UosSpiSeqWriterEnd(UosSpiSeqWriter *w);
