#ifndef RIG_SPI_PROBE_H
#define RIG_SPI_PROBE_H
#include <stdint.h>
typedef struct {uint32_t address;uint8_t expected,actual;} RigSpiFailure;
extern RigSpiFailure rig_spi_failure;
typedef struct {uint8_t ready,timed,fast,slow,original[6];} RigSpiReport;
extern RigSpiReport rig_spi_report;
uint16_t RigSpiJson(char *out,uint16_t capacity);
/* 1=pass, 0=mismatch, 2=SPI transfer timeout. Preserves sampled locations. */
uint8_t RigSpiReference(uint8_t slow);
#endif
