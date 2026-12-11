UZEBOX_ROOT ?= ../../../../uzebox-master
KERNEL_DIR = $(UZEBOX_ROOT)/kernel
CC = avr-gcc
PYTHON ?= python3
ROM_BUILD := $(shell $(PYTHON) ../../UzenetRadio/tools/uzenet_rom_metadata.py ../official-rom.json --field build)
CFLAGS = -DROM_BUILD=$(ROM_BUILD)UL -mmcu=atmega644 -DF_CPU=28636360UL -Os -std=gnu99 -Wall -ffunction-sections -fdata-sections -I$(KERNEL_DIR) -I../../UzenetRadio
CFLAGS += -DSOUND_MIXER=3 -DNO_CHANNELS=1 -DCUSTOM_MIXER_FILE='"$(abspath ../../UzenetRadio/radioMixer/soundMixerRadio.s)"' -DAUDIO_OUT_HSYNC_CYCLES=135 -DAUDIO_OUT_VSYNC_CYCLES=68 -DVIDEO_MODE=5 -DINTRO_LOGO=0 -DSCREEN_TILES_V=28 -DUART=1 -DUART_RX_BUFFER_SIZE=256 -DUART_TX_BUFFER_SIZE=2
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o battleship.o uzenet_boot_client.o
.PHONY: all
all: FNBATTLE.UZE
%.o: $(KERNEL_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@
%.o: $(KERNEL_DIR)/%.s
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
$(OBJECTS): Makefile ../official-rom.json
battleship.o: ../battleship.c ../tiles.inc ../../UzenetRadio/uzenet_boot_client.h
	$(CC) $(CFLAGS) -c $< -o $@
uzenet_boot_client.o: ../../UzenetRadio/uzenet_boot_client.c ../../UzenetRadio/uzenet_boot_client.h
	$(CC) $(CFLAGS) -c $< -o $@
battleship.elf: $(OBJECTS)
	$(CC) -mmcu=atmega644 -Wl,--gc-sections -o $@ $(OBJECTS)
	avr-size $@
battleship.hex: battleship.elf
	avr-objcopy -O ihex -R .eeprom $< $@
FNBATTLE.UZE: battleship.hex ../gameinfo.properties
	$(UZEBOX_ROOT)/bin/packrom $< $@ ../gameinfo.properties


uzeboxSoundEngineCore.o: ../../UzenetRadio/radioMixer/soundMixerRadio.s
