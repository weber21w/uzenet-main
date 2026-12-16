# Standalone ArduGolf source release: all runtime assets stay in one UZE.
CXX ?= c++
.PHONY: all test clean
all: tools/packrom
	$(MAKE) -C default KERNEL_DIR=../kernel UZEBIN_DIR=../tools/
	test -d build || mkdir build
	cp default/ArduGolf.uze build/ARDUGOLF.UZE

test: all

clean:
	$(MAKE) -C default KERNEL_DIR=../kernel UZEBIN_DIR=../tools/ clean
	rm -rf build tools/packrom

tools/packrom: tools/packrom.cpp
	$(CXX) -O2 -DLINUX $< -o $@
