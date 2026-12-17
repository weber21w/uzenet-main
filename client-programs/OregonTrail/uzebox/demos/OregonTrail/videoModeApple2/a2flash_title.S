#include <avr/io.h>
#include "defines.h"

/* Two 41-byte SRAM scanline buffers used only by the no-SPI boot-title
 * renderer.  They were referenced by videoModeCore.s but Pass 43 never
 * actually defined them, which produced the a2flash_line0/1 link errors. */
.section .bss.a2flash_lines,"aw",@nobits
.global a2flash_line0
.global a2flash_line1
a2flash_line0:
    .skip 41
a2flash_line1:
    .skip 41

#include "a2flash_title.inc"
