.PHONY: all test verify clean
all: uzebox/bin/packrom
	mkdir -p uzebox/demos/OregonTrail/tests/results
	$(MAKE) -C uzebox/demos/OregonTrail/default
	cmp release/OREGON85.UZE uzebox/demos/OregonTrail/default/OREGON85.UZE
uzebox/bin/packrom: uzebox/tools/packrom/packrom.cpp
	mkdir -p uzebox/bin
	$(CXX) -O2 -o $@ $<
test: uzebox/bin/packrom
	mkdir -p uzebox/demos/OregonTrail/tests/results
	$(MAKE) -C uzebox/demos/OregonTrail/default preflight
verify:
	cd release && sha256sum -c SHA256SUMS.txt
clean:
	$(MAKE) -C uzebox/demos/OregonTrail/default clean
