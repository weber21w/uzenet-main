.PHONY: all clean check emulator-check avr-check four-check
all clean check:
	$(MAKE) -C default $@
emulator-check: all
	python3 tests/check_emulator.py --emulator "$(EMULATOR)"
avr-check: all
	$(MAKE) -C default avr-fixture
	python3 tests/check_emulator.py --emulator "$(EMULATOR)" --fixture
four-check: all
	python3 tests/run_four_emulators.py --emulator "$(EMULATOR)"
