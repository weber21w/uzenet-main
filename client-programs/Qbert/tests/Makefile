CC = gcc
TEST_BIN ?= /tmp/qbert-coop-tests
UZENET_ROOT ?= ../build/uzenet-current
GRAPHICS_BIN ?= ../build/qbert-graphics-tests

.PHONY: test avr-check

test: $(TEST_BIN)
	ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 $(TEST_BIN)

$(TEST_BIN): coop.c layout_reference.h host/uzebox.h ../Qbert.c ../Qbert.h ../Qbert.inc ../QbertClock.h
	$(CC) -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -Ihost coop.c -o $@

avr-check:
	avr-gcc -std=gnu99 -Wall -Wextra -Werror -Os -mmcu=atmega644 -DF_CPU=28636360UL -I../../../kernel -c ../Qbert.c -o /tmp/qbert-avr.o
	avr-size /tmp/qbert-avr.o

.PHONY: test-compact test-rle test-spans
test-spans:
	$(CC) -std=gnu99 -O2 -Wall -Wextra -Werror -fsanitize=address,undefined spans.c -o /tmp/qbert-span-tests
	ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 /tmp/qbert-span-tests
test-rle:
	$(CC) -std=gnu99 -O2 -Wall -Wextra -Werror -fsanitize=address,undefined rle.c -o /tmp/qbert-rle-tests
	ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 /tmp/qbert-rle-tests

test-compact:
	$(CC) -std=gnu99 -Wall -Wextra -Werror -fsanitize=address,undefined -Ihost -DQBERT_MAX_CREATURES=8 -DQBERT_MAX_DISCS=6 -DQBERT_MAX_PARTICLES=6 -DQBERT_MAX_STARS=4 coop.c -o /tmp/qbert-compact-tests
	ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 /tmp/qbert-compact-tests

.PHONY: test-graphics
test-graphics: $(GRAPHICS_BIN)
	$(GRAPHICS_BIN) ../verification/graphics-row-results.json

$(GRAPHICS_BIN): graphics.c ../Qbert.c ../Qbert.h ../Qbert.inc ../QbertVideo.c ../QbertVideo.h ../QbertCoproc.h ../QbertClock.h ../QbertDamage.h ../QbertSpans.h ../data/QbertCoprocAssets.h $(UZENET_ROOT)/custom-firmware/src/uzenet_coproc.c $(UZENET_ROOT)/custom-firmware/src/uzenet_coproc_cpu.c
	mkdir -p ../build
	$(CC) -std=gnu99 -O2 -DCOPROC_ENABLE_68K=0 -DQBERT_MAX_CREATURES=8 -DQBERT_MAX_DISCS=6 -DQBERT_MAX_PARTICLES=6 -DQBERT_MAX_STARS=4 -Ihost -I$(UZENET_ROOT)/custom-firmware/include graphics.c $(UZENET_ROOT)/custom-firmware/src/uzenet_coproc.c $(UZENET_ROOT)/custom-firmware/src/uzenet_coproc_cpu.c -lm -o $@

.PHONY: test-native-graphics
test-native-graphics:
	$(CC) -std=gnu99 -O2 -DCOPROC_ENABLE_68K=0 -DQBERT_TEST_NATIVE -DQBERT_PLATFORM_STUBS_OFF -DQBERT_MAX_CREATURES=8 -DQBERT_MAX_DISCS=6 -DQBERT_MAX_PARTICLES=6 -DQBERT_MAX_STARS=4 -Ihost -I$(UZENET_ROOT)/custom-firmware/include graphics.c ../native/NativeRaster.c $(UZENET_ROOT)/custom-firmware/src/uzenet_coproc.c $(UZENET_ROOT)/custom-firmware/src/uzenet_coproc_cpu.c -lm -o ../build/native-graphics-tests
	cd .. && build/native-graphics-tests build/native-oracle-row-results.json
