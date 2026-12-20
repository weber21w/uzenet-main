# Standalone production build; all kernel/packrom inputs are in this directory.
CXX ?= c++
KERNEL_DIR ?= $(CURDIR)/kernel
SOURCE_COMMIT ?= $(shell git rev-parse HEAD)
SOURCE_REPOSITORY ?= weber21w/uzenet-main

.PHONY: all test host-tests ci-release clean verify-kernel
all: build/bin/packrom verify-kernel
	$(MAKE) -C default UZENET=1 KERNEL_DIR="$(abspath $(KERNEL_DIR))" UZEBIN_DIR="$(CURDIR)/build/bin/" all

build/bin/packrom: tools/packrom.cpp
	mkdir -p build/bin
	$(CXX) -O3 -DLINUX $< -o $@

verify-kernel:
	sha256sum --check --quiet kernel/SHA256SUMS.txt

host-tests:
	sh tools/run_title_demo_tests.sh
	sh tools/run_break_power_tests.sh
	sh tools/run_host_tests.sh
	sh tools/run_uzenet_tests.sh
	sh tools/run_bitmap_tests.sh

test: all host-tests

ci-release: test
	python3 tools/prepare_ci_release.py --commit "$(SOURCE_COMMIT)" --repository "$(SOURCE_REPOSITORY)"

clean:
	$(MAKE) -C default clean
	rm -rf build tools/packing_verify_build
