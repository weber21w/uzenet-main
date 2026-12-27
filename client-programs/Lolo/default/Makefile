###############################################################################
# Makefile for Adventures of Lolo Collection (Uzebox Mode 74, single-file UZE)
###############################################################################

PROJECT = Lolo
GAME = ADV_LOLO
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO = ../gameinfo.properties
UZEBOX_ROOT ?= $(if $(wildcard ../../../kernel),../../..,$(if $(wildcard ../../../../uzebox-master/kernel),../../../../uzebox-master,../../../../uzebox))
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin/
PACKROM ?= $(UZEBIN_DIR)packrom
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
PYTHON ?= python3
ROMS_DIR ?=
ROM_ARGS := $(if $(ROMS_DIR),--roms "$(ROMS_DIR)",)

COMMON = -mmcu=$(MCU)

CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -gdwarf-2 -std=gnu99
CFLAGS += -DF_CPU=28636360UL -Os -mcall-prologues -mrelax -mstrict-X -finline-limit=4 -fsigned-char
CFLAGS += -ffunction-sections -fdata-sections -ffreestanding -fomit-frame-pointer -fmerge-all-constants
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += -include ../src/kconf.h

ASMFLAGS = $(COMMON) $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map -Wl,--gc-sections -Wl,--relax

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom --set-section-flags=.eeprom="alloc,load" --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS = lolo_video_core.o lolo_audio_inline.o un_minimal_avr.o uzeboxCore.o uzeboxVideoEngine.o bootlib.o spiram.o lolo_blit.o main.o
INCLUDES = -I"$(KERNEL_DIR)" -I".."

all: assets $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

assets: ../data/generated/lolo_bg_tiles.inc ../data/generated/lolo_sprites.inc ../data/generated/lolo_sfx.inc ../src/lolo_assets.h $(GAME).DAT

../data/generated/lolo_bg_tiles.inc ../data/generated/lolo_sprites.inc ../data/generated/lolo_sfx.inc ../src/lolo_assets.h $(GAME).DAT: ../tools/build_lolo_assets.py ../tools/coop_levels.py ../tools/coop_floors_1_10.py ../tools/coop_floors_11_20.py
	$(PYTHON) ../tools/build_lolo_assets.py $(ROM_ARGS)

lolo_video_core.o: ../src/lolo_video_core.S ../src/lolo_m74.S ../src/lolo_m74_scloop.S ../src/kconf.h ../data/generated/lolo_bg_tiles.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c ../src/kconf.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c ../src/kconf.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

bootlib.o: ../src/lolo_bootlib.S ../src/kconf.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s ../src/kconf.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -DSPIRAM_RELAX_GUARD -c $< -o $@

lolo_blit.o: ../src/lolo_blit.S ../src/kconf.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

lolo_audio_inline.o: ../src/lolo_audio_inline.S ../src/kconf.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

un_minimal_avr.o: ../src/un_minimal_avr.S ../src/kconf.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -DUN_MINIMAL_BAUD_SWITCH=0 -DUN_MINIMAL_SNAPSHOT_RX=0 -c $<

main.o: ../main.c ../src/kconf.h ../src/lolo_assets.h ../src/lolo_types.h ../src/lolo_sd.h ../src/lolo_coproc.h ../src/lolo_audio.h ../src/lolo_render.h ../src/lolo_net.h ../src/un_minimal.h ../src/un_wire.h ../src/lolo_logic.h ../src/lolo_ui.h ../data/generated/lolo_sprites.inc ../data/generated/lolo_sfx.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: %.hex $(INFO) $(GAME).DAT
	$(PACKROM) $< $@ $(INFO)

size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

.PHONY: clean assets
clean:
	-rm -rf $(OBJECTS) $(GAME).elf $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).map $(GAME).uze dep/*

-include $(shell mkdir -p dep 2>/dev/null) $(wildcard dep/*)
