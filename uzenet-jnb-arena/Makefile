FIRMWARE ?= ../custom-firmware
SOURCES = $(addprefix $(FIRMWARE)/src/un_,wire.c endpoint.c services.c game.c client.c direct.c relay.c pace.c oob.c)
CC ?= cc
CFLAGS ?= -O2 -g -std=c99 -Wall -Wextra -Werror
GAME ?= ../client-programs/JumpnBump
.PHONY: all manifest test test-endpoint clean
all: build/jnb-engine.so
build/jnb-engine.so: engine.c ../custom-firmware/include/un_jnb_arena.h $(wildcard $(GAME)/gameplay/*ref.inc) $(GAME)/JumpnBump.c $(GAME)/JumpnBump.h $(GAME)/gameplay/jnb_bot_routes.h $(GAME)/gameplay/jnb_bot_routes.inc build_tables.py $(wildcard stubs/avr/*.h)
	mkdir -p build
	python3 build_tables.py
	$(CC) $(CFLAGS) -Wno-missing-braces -Wno-unused-function -fPIC -fvisibility=hidden -ffunction-sections -fdata-sections -shared -Wl,--gc-sections -Wl,--no-undefined -Istubs -I$(GAME)/tests/stubs -I../custom-firmware/include engine.c build/routes.c -o $@
manifest: all
	python3 build_manifest.py
test: all test-endpoint
	$(CC) $(CFLAGS) -Wno-unused-function -Wno-missing-braces -ffunction-sections -fdata-sections -Wl,--gc-sections -Istubs -I$(GAME)/tests/stubs -I../custom-firmware/include tests/test_engine.c build/routes.c -o build/test-engine
	build/test-engine
	$(CC) $(CFLAGS) -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Wno-unused-function -Wno-missing-braces -ffunction-sections -fdata-sections -Wl,--gc-sections -Istubs -I$(GAME)/tests/stubs -I../custom-firmware/include tests/test_engine.c build/routes.c -o build/test-engine-sanitized
	ASAN_OPTIONS=detect_leaks=0 build/test-engine-sanitized
test-endpoint:
	mkdir -p build
	$(CC) $(CFLAGS) -I$(FIRMWARE)/include tests/test_endpoint.c $(SOURCES) $(FIRMWARE)/tests/relay_crypto.c -lcrypto -o build/test-endpoint
	build/test-endpoint
clean:
	rm -rf build
