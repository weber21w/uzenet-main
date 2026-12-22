/* The game composes frames in the foreground. Keep the kernel callback
 * as a return-only routine to preserve its timing in the VSYNC ISR. */
.section .text.VideoModeVsync,"ax",@progbits
.global VideoModeVsync
.type VideoModeVsync,@function
VideoModeVsync:
    ret
.size VideoModeVsync,.-VideoModeVsync

#include "joust_palette_data.inc"
