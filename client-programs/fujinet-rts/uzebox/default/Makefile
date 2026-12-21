# Derived from ../fujinet-5cardstud/default/Makefile.
UZENET_ROOT ?= ../../../..
UZEBOX_ROOT ?= ../../../../../uzebox-master
RADIO_DIR = $(UZENET_ROOT)/client-programs/UzenetRadio
KERNEL_DIR = $(UZEBOX_ROOT)/kernel
PYTHON ?= python3
CC = avr-gcc
ROM_BUILD := $(shell $(PYTHON) $(RADIO_DIR)/tools/uzenet_rom_metadata.py ../official-rom.json --field build)
MIXER = $(abspath ../../../fujinet-common/soundMixerFujinetRadioUart.s)
CFLAGS = -DRTS_BUILD=$(ROM_BUILD)UL -mmcu=atmega644 -DF_CPU=28636360UL -Os -fno-tree-switch-conversion -std=gnu99 -Wall -ffunction-sections -fdata-sections -gdwarf-2 -I$(KERNEL_DIR) -I$(RADIO_DIR) -I$(UZENET_ROOT)/uzenet-uzebox-client
CFLAGS += -DRADIO_RX_BYTES=704 -DSOUND_MIXER=3 -DNO_CHANNELS=1 -DCUSTOM_MIXER_FILE='"$(MIXER)"' -DAUDIO_OUT_HSYNC_CYCLES=135 -DAUDIO_OUT_VSYNC_CYCLES=68 -DVIDEO_MODE=3 -DRESOLUTION_EXT=1 -DVRAM_TILES_H=32 -DRAM_TILES_COUNT=4 -DMAX_SPRITES=0 -DSNES_MOUSE=0 -DCONTROLLERS_VSYNC_READ=0 -DINTRO_LOGO=0 -DSCREEN_TILES_V=28 -DFIRST_RENDER_LINE=20 -DUART=1 -DUART_RX_BUFFER_SIZE=256 -DUART_TX_BUFFER_SIZE=2
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o rts.o uzenet_boot_client.o radio_uart.o
ifeq ($(OS),Windows_NT)
PACKROM ?= $(UZEBOX_ROOT)/tools/packrom/packrom.exe
else
PACKROM ?= $(UZEBOX_ROOT)/bin/packrom
endif
.PHONY: all
all: FN_RTS.UZE
%.o: $(KERNEL_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@
%.o: $(KERNEL_DIR)/%.s
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
$(OBJECTS): Makefile ../official-rom.json
rts.o: ../rts.c ../graphics.h ../../shared/wire.h ../../shared/roster.h ../../shared/buildings.h ../mouse_input.h ../uart.inc $(UZENET_ROOT)/uzenet-uzebox-client/uzenet_rom_identity.h $(RADIO_DIR)/radio_uart.h
	$(CC) $(CFLAGS) -c $< -o $@
uzenet_boot_client.o: $(RADIO_DIR)/uzenet_boot_client.c $(RADIO_DIR)/uzenet_boot_client.h
	$(CC) $(CFLAGS) -c $< -o $@
radio_uart.o: $(RADIO_DIR)/radio_uart.c $(RADIO_DIR)/radio_uart.h
	$(CC) $(CFLAGS) -c $< -o $@
rts.elf: $(OBJECTS)
	$(CC) -mmcu=atmega644 -Wl,--gc-sections,-Map=rts.map -o $@ $(OBJECTS)
	avr-size -C --mcu=atmega644 $@
rts.hex: rts.elf
	avr-objcopy -O ihex -R .eeprom $< $@
FN_RTS.UZE: rts.hex ../gameinfo.properties
	$(PACKROM) $< $@ ../gameinfo.properties
uzeboxSoundEngineCore.o: ../../../fujinet-common/soundMixerFujinetRadioUart.s
