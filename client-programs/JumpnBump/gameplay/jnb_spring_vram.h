#ifndef JNB_SPRING_VRAM_H
#define JNB_SPRING_VRAM_H
#define JNB_SPRING_ROW_START 19044
#define JNB_SPRING_ROW_STRIDE 88
#ifndef __ASSEMBLER__
#include <stdint.h>
/* Default map in SPI bank zero; rows are one tile-major six-tile flash frame. */
void JnbWriteSpringRows(const uint16_t *rows,uint16_t pixel_base);
#endif
#endif
