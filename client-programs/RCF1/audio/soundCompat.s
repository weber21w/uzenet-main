/* Stock uzeboxCore.c initializes the normal mixer bookkeeping even though
 * this project supplies a custom scanline mixer.  Provide only the storage it
 * touches during startup; no stock sound engine object is linked. */
.section .bss
.global mixer
mixer:
    .space 32
.global tr4_barrel_lo
tr4_barrel_lo:
    .space 1
.global tr4_barrel_hi
tr4_barrel_hi:
    .space 1
.global tr4_params
tr4_params:
    .space 1

/* Kept for compatibility with kernel headers/functions that may survive a
 * non-LTO build.  The smoke-test application does not use the stock player. */
.global tracks
tracks:
    .space 32
