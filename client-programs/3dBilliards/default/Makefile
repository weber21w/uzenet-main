# ESP8266 Coprocessor 256-Color 3D Edition is the production renderer.
# Legacy builds remain available explicitly with make COPROC=0 (or BITMAP=0).
COPROC ?= 1
ifeq ($(COPROC),1)
include ../coproc/coproc.mk
else
BITMAP ?= 1
ifeq ($(BITMAP),1)
include ../spi_bitmap.mk
else
include Makefile.mode13
endif
endif
