#pragma once
#include <stdint.h>

#define A2HGR_WIDTH          280u
#define A2HGR_HEIGHT         192u
#define A2HGR_BYTES_PER_ROW   40u
#define A2HGR_LINEAR_BYTES  7680u
#define A2HGR_PAGE_BYTES    8192u

/* Native framebuffer layout in SPI RAM is linear HGR: 192 rows x 40 bytes.
 * Each byte is unchanged Apple II HGR data: bits 0..6 are pixels; bit 7 is
 * the purple/green vs blue/orange phase selector.
 */
void A2HgrSetFramebufferBase(uint32_t spi_addr);
uint32_t A2HgrGetFramebufferBase(void);

/* These high-level drawing helpers are intentionally separated from the
 * scanline renderer.  The project-specific SPI-RAM adapter supplies the block
 * reads/writes so game code never touches timing-critical renderer state.
 */
typedef void (*A2HgrSpiReadFn)(uint32_t addr, void *dst, uint16_t len);
typedef void (*A2HgrSpiWriteFn)(uint32_t addr, const void *src, uint16_t len);
void A2HgrBindSpi(A2HgrSpiReadFn rd, A2HgrSpiWriteFn wr);

void A2HgrClear(uint8_t hgr_byte);
void A2HgrReadRow(uint8_t y, uint8_t row[A2HGR_BYTES_PER_ROW]);
void A2HgrWriteRow(uint8_t y, const uint8_t row[A2HGR_BYTES_PER_ROW]);
void A2HgrLoadLinear(const uint8_t *src7680);

/* Plot one Apple HGR bit while preserving that byte's phase bit. */
void A2HgrPlotMono(uint16_t x, uint8_t y, uint8_t on);

/* Set/clear the Apple phase bit for one seven-pixel byte cell. */
void A2HgrSetPhaseCell(uint8_t byte_x, uint8_t y, uint8_t phase);
