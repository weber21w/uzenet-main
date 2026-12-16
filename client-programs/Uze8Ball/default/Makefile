# SPI-RAM bitmap is the production renderer. Legacy builds remain available
# explicitly with make BITMAP=0 (or -f Makefile.mode13).
BITMAP ?= 1
ifeq ($(BITMAP),1)
include ../spi_bitmap.mk
else
include Makefile.mode13
endif
