# Bundled Uzebox kernel subset

Copied byte-for-byte from the kernel used to build the validated ArduGolf ROM.
The source files retain their original authorship and GPL notices. The bundled
COPYING contains GPL version 3. Only files needed by the selected Mode 23,
four-channel inline mixer, UART=3 and SD/SPI RAM build are included.

The root Makefile selects this kernel without changing default/Makefile, so the
original compilation options and compatibility fingerprint are preserved.
