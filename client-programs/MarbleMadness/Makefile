PYTHON ?= python3

.PHONY: all build verify clean
all: build

build:
	$(PYTHON) -B tools/campaign.py

verify: build
	$(PYTHON) -B tools/verify_campaign.py

clean:
	rm -rf build
