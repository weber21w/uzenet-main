UZEBOX_ROOT ?= $(abspath ../../../uzebox-master)
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin
FIRMWARE ?= $(abspath ../../custom-firmware)
CC = avr-gcc
CPPFLAGS = -I. -I$(KERNEL_DIR) -I$(FIRMWARE)/client -I$(FIRMWARE)/include
OPTIONS = -DF_CPU=28636360UL -DVIDEO_MODE=2 -DINTRO_LOGO=0 -DMIXER_CHAN4_TYPE=0 -DSCREEN_SECTIONS_COUNT=2 -DINCLUDE_DEFAULT_WAVES=1 -DVRAM_TILES_V=34 -DFRAME_LINES=200 -DCONTROLLERS_VSYNC_READ=0
CFLAGS = -mmcu=atmega644 -Os -mcall-prologues -g -std=gnu99 -Wall -Wextra -Wno-unused-parameter -Wno-pointer-sign -fsigned-char -ffunction-sections -fdata-sections -fno-common -fno-toplevel-reorder -MMD -MP $(OPTIONS)
SRC = Zombienator.c structures.c videoengine.c mechanics.c necromancy.c guns.c zgame.c zinput.c zstate.c zrender.c znetwork.c zsnapshot.c zauthority.c
KERNEL_C = uzeboxCore uzeboxSoundEngine uzeboxVideoEngine
# Place ordinary code before the mixer's 256-byte-aligned waves, using padding
# for code without changing raster instruction lengths or timing.
OBJ = build/uzeboxVideoEngineCore.o $(SRC:%.c=build/%.o) build/uzeboxCore.o build/uzeboxSoundEngineCore.o build/uzeboxSoundEngine.o build/uzeboxVideoEngine.o build/spiram.o build/diskio.o build/un_minimal_avr.o build/un_uart_avr.o
.PHONY: all test test-network emulator FORCE
all: default/ZOMBNET.UZE
build:
	mkdir -p build
build/kernel/uzeboxVideoEngineCore.s build/kernel/uzeboxSoundEngineCore.s &: tools/prepare_kernel.py network_kernel/network_uart.S network_kernel/soundMixerVsync.s $(KERNEL_DIR)/uzeboxVideoEngineCore.s $(KERNEL_DIR)/uzeboxSoundEngineCore.s $(KERNEL_DIR)/videoMode2/videoMode2.s | build
	python3 tools/prepare_kernel.py $(KERNEL_DIR)
build/%.o: %.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
# Mode 2 indexes fonts beyond the tile/title arrays. Keep their original
# contiguous PROGMEM layout and retain fonts even without a C reference.
build/structures.o: structures.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -fno-data-sections -c $< -o $@
$(KERNEL_C:%=build/%.o): build/%.o: $(KERNEL_DIR)/%.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/uzeboxVideoEngineCore.o: build/kernel/uzeboxVideoEngineCore.s
	$(CC) $(CPPFLAGS) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/uzeboxSoundEngineCore.o: build/kernel/uzeboxSoundEngineCore.s
	$(CC) $(CPPFLAGS) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/spiram.o: $(KERNEL_DIR)/spiram.s | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/un_minimal_avr.o: $(FIRMWARE)/client/un_minimal_avr.S | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/un_uart_avr.o: $(FIRMWARE)/client/un_uart_avr.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/ZOMBNET.elf: $(OBJ)
	$(CC) -mmcu=atmega644 -Wl,--gc-sections,--relax,-Map=build/ZOMBNET.map $(OBJ) -o $@
	avr-size -C --mcu=atmega644 $@
	python3 tools/check_assets.py $@
build/ZOMBNET.hex: build/ZOMBNET.elf
	avr-objcopy -O ihex -R .eeprom $< $@
default/ZOMBNET.UZE: build/ZOMBNET.hex gameinfo.properties
	cd default && $(UZEBIN_DIR)/packrom ../build/ZOMBNET.hex ZOMBNET.UZE ../gameinfo.properties
data/collision.inc: tools/build_map.py data/map.inc
	python3 tools/build_map.py
build/zstate.o: data/collision.inc
data/network_compat.h: FORCE data/collision.inc
	python3 tools/build_compat.py $(KERNEL_DIR) $(FIRMWARE) '$(OPTIONS)'
build/znetwork.o: data/network_compat.h
build/Zombienator-test.o: Zombienator.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -DZ_TEST -c $< -o $@
build/rollback-test.o: tests/rollback_avr.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/ROLLBACK.elf: $(filter-out build/Zombienator.o,$(OBJ)) build/Zombienator-test.o build/rollback-test.o
	$(CC) -mmcu=atmega644 -Wl,--gc-sections,-Map=build/ROLLBACK.map $^ -o $@
build/ROLLBACK.UZE: build/ROLLBACK.elf
	avr-objcopy -O ihex -R .eeprom $< build/ROLLBACK.hex
	cd default && $(UZEBIN_DIR)/packrom ../build/ROLLBACK.hex ../build/ROLLBACK.UZE ../gameinfo.properties
test: build/ROLLBACK.UZE
	python3 tools/check_rollback_avr.py
build/perf-test.o: tests/perf_avr.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/PERF.elf: $(filter-out build/Zombienator.o,$(OBJ)) build/Zombienator-test.o build/perf-test.o
	$(CC) -mmcu=atmega644 -Wl,--gc-sections,-Map=build/PERF.map $^ -o $@
build/PERF.UZE: build/PERF.elf
	avr-objcopy -O ihex -R .eeprom $< build/PERF.hex
	cd default && $(UZEBIN_DIR)/packrom ../build/PERF.hex ../build/PERF.UZE ../gameinfo.properties
test-network: default/ZOMBNET.UZE
	python3 tools/check_authority_network.py
	PLAYERS=4 python3 tools/check_authority_network.py
emulator:
	python3 tools/build_stack_probe_emulator.py
-include $(wildcard build/*.d)
