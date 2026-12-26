####################
# Makefile for Sokoban World (PC Engine Authentic Audio Edition)
####################

## General Flags
PROJECT = SOKOWRLD
GAME= SOKOWRLD
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO=../gameinfo.properties
UZEBOX_ROOT ?= ../../..
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin

## Kernel settings (local videoMode3core.s + uzeboxVideoEngineCore.s + custom PCE mixer)
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
LOCAL_KERNEL_DIR = ../kernel
PCE_AUDIO_DIR = ../pce_audio
NET_DIR = ../net
PYTHON ?= python3
PFF_OPTIONS = -D_FS_USE_WRITE=1 -D_FS_USE_LSEEK=1 -D_PF_USE_WRITE=1
PFF_OPTIONS += -DPF_USE_WRITE=1 -DPF_USE_LSEEK=1
KERNEL_OPTIONS  = -DVIDEO_MODE=3 -DSOUND_MIXER=3 -DNO_CHANNELS=1 -DCUSTOM_SOUND_MIXER=1
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=224 -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DINTRO_LOGO=0 -DRAM_TILES_COUNT=30 -DMAX_SPRITES=20 -DTRUE_RANDOM_GEN=0 -DSPRITE_RAM_ENABLE=0
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0 $(PFF_OPTIONS)

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections,--relax -flto -mstrict-X -finline-limit=4

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -mcall-prologues -mstrict-X -finline-limit=4 -fsigned-char -ffunction-sections
CFLAGS += -fdata-sections -ffreestanding -fomit-frame-pointer -fmerge-all-constants -flto
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)

## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

## Objects that must be built in order to link
OBJECTS = uzeboxVideoEngineCore.o soundMixerPce.o soko_net.o un_minimal_avr.o uzeboxCore.o uzeboxVideoEngine.o pce_driver.o pce_audio.o pff.o diskio.o soko_coop.o $(GAME).o

## Objects explicitly added by the user
LINKONLYOBJECTS =

## Include Directories (LOCAL_KERNEL_DIR first so VMODE_ASM_SOURCE picks local videoMode3core.s)
INCLUDES = -I"$(LOCAL_KERNEL_DIR)" -I"$(KERNEL_DIR)" -I"$(PCE_AUDIO_DIR)"

## Resources
CUSTOM_DATA = SOKOWRLD.DAT

## Build
all: prepare-data $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

.PHONY: reset-custom-data check prepare-data

check:
	$(PYTHON) ../tools/verify_call_arity.py
	$(PYTHON) ../tools/verify_mouse_input.py
	$(PYTHON) ../tools/verify_ram_tile_lifetimes.py
	$(PYTHON) ../tools/verify_audio_compaction.py
	KERNEL_DIR=$(KERNEL_DIR) $(PYTHON) ../tools/check_pce_cycles.py
	$(PYTHON) ../tools/verify_sd_dependency.py
	$(PYTHON) ../tools/verify_editor_tools.py
	$(PYTHON) ../tools/verify_coop_levels.py
	$(PYTHON) ../tests/test_custom_levels.py

# Keep read-only stock/solution/PCE-audio data current while preserving all
# authored custom slots. Migrates older v2/v3/v4 layouts automatically.
prepare-data:
	$(PYTHON) ../tools/make_sokodata.py --ensure $(CUSTOM_DATA)

reset-custom-data:
	$(PYTHON) ../tools/make_sokodata.py --force $(CUSTOM_DATA)

## Kernel options are compile-time; rebuild every object when they change.
$(OBJECTS): Makefile

## Compile Kernel files
diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

pff.o: $(KERNEL_DIR)/petitfatfs/pff.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzeboxVideoEngineCore.o: $(LOCAL_KERNEL_DIR)/uzeboxVideoEngineCore.s $(LOCAL_KERNEL_DIR)/videoMode3/videoMode3core.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

## Compile PCE Audio & Dual-Mode Mixer
soundMixerPce.o: $(PCE_AUDIO_DIR)/soundMixerPce.s $(PCE_AUDIO_DIR)/pce_waves_avr.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

pce_driver.o: $(PCE_AUDIO_DIR)/pce_driver.c $(PCE_AUDIO_DIR)/pce_driver.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

pce_audio.o: $(PCE_AUDIO_DIR)/pce_audio.c $(PCE_AUDIO_DIR)/pce_audio.h $(PCE_AUDIO_DIR)/pce_driver.h $(PCE_AUDIO_DIR)/pce_rom_tables.h $(PCE_AUDIO_DIR)/uzenet_coproc.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

## Compile UzeNet minimal client & game sources
un_minimal_avr.o: $(NET_DIR)/un_minimal_avr.S $(NET_DIR)/un_minimal.h $(NET_DIR)/un_wire.h
	$(CC) $(INCLUDES) -I"$(NET_DIR)" $(ASMFLAGS) -c $<

soko_coop.o: ../soko_coop.c ../soko_coop.h $(PCE_AUDIO_DIR)/pce_audio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

soko_net.o: $(NET_DIR)/soko_net.c ../soko_coop.h $(NET_DIR)/un_minimal.h $(PCE_AUDIO_DIR)/pce_audio.h
	$(CC) $(INCLUDES) -I"$(NET_DIR)" $(CFLAGS) -fno-lto -c $<

$(GAME).o: ../SOKOWRLD.c ../soko_coop.h $(PCE_AUDIO_DIR)/pce_audio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

## Link
$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: $(TARGET) prepare-data
	$(UZEBIN_DIR)/packrom $(GAME).hex $@ $(INFO)

size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

## Clean target
.PHONY: clean
clean:
	-rm -rf $(OBJECTS) $(GAME).elf $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).map $(GAME).uze dep/*

## Other dependencies
-include $(shell mkdir -p dep 2>/dev/null) $(wildcard dep/*)
