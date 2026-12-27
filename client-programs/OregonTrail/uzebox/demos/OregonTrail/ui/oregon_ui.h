#pragma once
#include <stdint.h>

/* HGR-resident user-interface helpers. These run outside active rendering and
 * therefore favor a compact/simple SPI-RAM implementation over cycle tricks. */
void OregonUiClear(void);
void OregonUiDrawFirstTitle(uint8_t y);
void OregonUiDrawFlourish(uint8_t y);
void OregonUiDrawTopTenTitle(uint8_t y);
void OregonUiClearChars(uint8_t col, uint8_t y, uint8_t count);
void OregonUiPutChar(uint8_t col, uint8_t y, uint8_t ch, uint8_t inverse);
void OregonUiPrint(uint8_t col, uint8_t y, const char *s, uint8_t inverse);
void OregonUiPrintCentered(uint8_t y, const char *s, uint8_t inverse);
uint8_t OregonUiPrintWrapped(uint8_t col, uint8_t y, uint8_t width,
                          const char *s, uint8_t line_step);
void OregonUiPrintC(uint8_t col,uint8_t y,uint16_t rel,uint8_t inverse);
void OregonUiPrintCenteredC(uint8_t y,uint16_t rel,uint8_t inverse);
void OregonUiCopyC(char *dst,uint8_t cap,uint16_t rel);
void OregonUiFillByteRect(uint8_t byte_x, uint8_t y, uint8_t byte_w, uint8_t h, uint8_t raw);
void OregonUiFillArtifactBand(uint8_t y, uint8_t h, uint8_t phase, uint8_t odd_color);
void OregonUiBlitLinearRowsC(uint8_t byte_x,uint8_t y,uint8_t byte_w,uint8_t h,
                             uint16_t rel,uint8_t transparent_or);

/* Exact proportional MECC HGR font extracted from original Disk 1.
 * Coordinates are pixels, not 7-pixel cells. hspace matches MECC HSP. */
uint16_t OregonUiMeccTextWidth(const char *s, uint8_t hspace);
uint16_t OregonUiMeccTextWidthC(uint16_t rel,uint8_t hspace);
void OregonUiMeccPutChar(uint16_t x, uint8_t y, uint8_t ch, uint8_t hspace, uint8_t inverse);
void OregonUiMeccPrint(uint16_t x, uint8_t y, const char *s, uint8_t hspace, uint8_t inverse);
void OregonUiMeccPrintC(uint16_t x,uint8_t y,uint16_t rel,uint8_t hspace,uint8_t inverse);
void OregonUiMeccPrintCenteredC(uint8_t y,uint16_t rel,uint8_t hspace,uint8_t inverse);
