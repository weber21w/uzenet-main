CC ?= cc
CFLAGS ?= -O2 -g -std=gnu11 -Wall -Wextra -Werror
FIRMWARE ?= ../custom-firmware
PREFIX ?= /opt/uzenet/doom-bots
BUNDLE ?= ../client-programs/DoomNew/default/MEGADOOM.UZE
SOURCES = $(addprefix $(FIRMWARE)/src/un_,wire.c endpoint.c services.c game.c client.c direct.c relay.c pace.c oob.c)

.PHONY: all simulations clean install test
all: build/uzenet-doom-bots simulations

build/uzenet-doom-bots: main.c transport.c transport.h $(SOURCES) $(wildcard $(FIRMWARE)/include/*.h)
	mkdir -p build
	$(CC) $(CFLAGS) -I$(FIRMWARE)/include main.c transport.c $(SOURCES) -pthread -ldl -lssl -lcrypto -o $@

simulations:
	python3 build.py --map all

test: all
	python3 tests/test_simulation.py
	python3 tests/test_clean_build.py
	python3 tests/test_network.py --map E1M1
	python3 tests/test_network.py --map MAP01

install: all
	install -d $(DESTDIR)$(PREFIX)/modules
	install -m 755 build/uzenet-doom-bots run.sh $(DESTDIR)$(PREFIX)/
	install -m 644 build/*.so $(DESTDIR)$(PREFIX)/modules/
	install -m 644 $(BUNDLE) $(DESTDIR)$(PREFIX)/MEGADOOM.UZE

clean:
	rm -rf build
