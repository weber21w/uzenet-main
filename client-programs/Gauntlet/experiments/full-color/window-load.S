/* Fixed-bank prototype packet: 744 main-map bytes, then 31 guard-row bytes.
 * SPI source 240000 (bank 3, offset 43392), above the atlas export.
 * FC_WORLD_MAP replaces this older camera-packet probe with a live window
 * of the complete 64x60 grid and its sixteen-color palette trailer.
 * Caller stages a complete packet before use and keeps its palette stable
 * until the next FullColorSceneInit (including after modal screens).
 * C ABI; no new SRAM. Must run while foreground owns descriptor memory.
 */
#include "spi-layout.h"
#ifdef FC_WORLD_MAP
#include "world-map-load.S"
#else
.global FullColorWindowLoad
FullColorWindowLoad:
    ldi r24,(FC_CAMERA_PACKET_BASE >> 16)
    ldi r22,lo8(FC_CAMERA_PACKET_BASE)
    ldi r23,hi8(FC_CAMERA_PACKET_BASE)
    ldi r20,0
    ldi r21,1
    ldi r18,lo8(744)
    ldi r19,hi8(744)
    call SpiRamReadInto
    ldi r24,((FC_CAMERA_PACKET_BASE+744) >> 16)
    ldi r22,lo8(FC_CAMERA_PACKET_BASE+744)
    ldi r23,hi8(FC_CAMERA_PACKET_BASE+744)
    ldi r20,lo8(FC_LAST_ROW)
    ldi r21,hi8(FC_LAST_ROW)
    ldi r18,31
    clr r19
    jmp SpiRamReadInto
#endif
