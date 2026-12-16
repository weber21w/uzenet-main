.DEFAULT_GOAL := all

.PHONY: all rom avr-test desktop-test test vector vector3 interop interop-secretbox interop-transit client-test avr clean

all rom:
	$(MAKE) -C default all

test: sd-test
	$(MAKE) -C tests test

.PHONY: sd-test
sd-test:
	python3 tests/test_sd_reserve.py

vector:
	python3 tools/reference_spake2.py

vector3:
	python3 tools/reference_wormhole_crypto.py

interop:
	python3 tools/crosscheck_c_spake2.py

interop-secretbox:
	python3 tools/crosscheck_secretbox_libsodium.py

interop-transit:
	python3 tools/crosscheck_transit_current.py

client-test:
	$(MAKE) -C tests uzenet

desktop-test:
	python3 tests/test_desktop_spi.py

avr-test:
	python3 tools/avr_smoke.py

avr:
	$(MAKE) -C avr all

clean:
	$(MAKE) -C default clean
	$(MAKE) -C tests clean
	$(MAKE) -C avr clean
