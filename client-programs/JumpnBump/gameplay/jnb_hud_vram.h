#ifndef JNB_HUD_VRAM_H
#define JNB_HUD_VRAM_H
#define JNB_HUD_ROW_STRIDE 88
#ifndef __ASSEMBLER__
#include <stdint.h>
/* Two flash arrays of eight row offsets; bank-zero map address. */
void JnbWriteHudRows(const uint16_t *tens,const uint16_t *ones,uint16_t pixel_base,uint16_t address);
#endif
#endif
