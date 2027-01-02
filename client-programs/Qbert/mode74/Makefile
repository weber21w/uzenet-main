.DEFAULT_GOAL := all
.PHONY: all game probe size
all: game
game:
	$(MAKE) -C game
	cp game/QBERT.UZE QBERT.UZE
size:
	$(MAKE) -C game size
probe:
	$(MAKE) -f Probe.mk all
