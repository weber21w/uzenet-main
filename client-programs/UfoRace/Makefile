.PHONY: all clean test
all:
	$(MAKE) -C default all
clean:
	$(MAKE) -C default clean
test:
	python3 Tools/test_network.py
	python3 Tools/check_rom.py default/UfoRace.uze
