PYTHON ?= python3

.PHONY: all build verify-release clean
all: build

build:
	$(PYTHON) -B tools/build.py

verify-release: build
	$(PYTHON) -B tools/verify_release.py
	$(PYTHON) -B tools/verify_release.py --rom release/MarbleMadness.uze

clean:
	rm -rf build
