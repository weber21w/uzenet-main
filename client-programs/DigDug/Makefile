.DEFAULT_GOAL := all
.PHONY: all clean check audit dist

all:
	$(MAKE) -C arcade/game-128k

clean:
	$(MAKE) -C arcade/game-128k clean

check:
	$(MAKE) -C arcade/game-128k check

audit:
	$(MAKE) -C arcade/game-128k audit

dist: all
	mkdir -p dist
	cp arcade/game-128k/DIGDUG-arcade-128k.uze dist/DIGDUG.UZE
