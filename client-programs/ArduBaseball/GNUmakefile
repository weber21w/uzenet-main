# Standalone repository entry point. Keep the original Makefile unchanged so
# its source-compatibility hash reproduces the verified cartridge exactly.
KERNEL_DIR ?= $(CURDIR)/vendor/uzebox/kernel
PACKROM ?= $(CURDIR)/vendor/uzebox/tools/packrom/packrom
include Makefile

dist/ArduBaseball.uze: $(PACKROM)
$(PACKROM): vendor/uzebox/tools/packrom/packrom.cpp
	$(CXX_HOST) -std=c++11 -O2 $< -o $@
CXX_HOST ?= c++
