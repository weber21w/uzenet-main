.DEFAULT_GOAL := all
###############################################################################
# UATOM — Acorn Atom (6502 1MHz + MC6847 GPU + 1-Bit Speaker APU) for Uzebox
###############################################################################
PROJECT = UATOM
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc

UZEBOX_ROOT ?= ../../../../uzebox-master
PACKROM ?= $(UZEBOX_ROOT)/bin/packrom
KERNEL_DIR ?= ../kernel

COMMON = -mmcu=$(MCU)
KERNEL_OPTIONS = -DUOS_REMOTE=0 -DUZEOS_BPP=2 -DUZEOS_COLOR5=1 -DUOS_COPROC=1
KERNEL_OPTIONS += -DUOS_VIDEO_TEST=0 -DUOS_GUI=0
KERNEL_OPTIONS += -DVIDEO_MODE=0 -DINTRO_LOGO=0 -DCENTER_ADJUSTMENT=0
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC -DCUSTOM_SOUND_MIXER=1
KERNEL_OPTIONS += -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=167 -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DUART=0 -DRAM_TILES_COUNT=0 -DMAX_SPRITES=0
KERNEL_OPTIONS += -DNO_EEPROM=1 -DNO_EXT_JOYPAD=1 -DNO_SOFT_RESET=1
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0 -DUZEOS_SPI_ARBITER=1
KERNEL_OPTIONS += -DPF_USE_DIR=1 -DPF_USE_LSEEK=1

INCLUDES = -I"$(KERNEL_DIR)" -I"$(KERNEL_DIR)/petitfatfs" -I".." -I"../scanlineMixer"

CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections -flto -MD -MP
CFLAGS += $(KERNEL_OPTIONS) -mcall-prologues

ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -Os -flto -mcall-prologues -Wl,-Map=$(PROJECT).map -Wl,-gc-sections
HEX_FLASH_FLAGS = -R .eeprom

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o \
	spiram.o soundMixerUOSBuffered.o audio_buffered.o uos_spi.o \
	pff.o diskio.o main.o

all: $(TARGET) $(PROJECT).hex $(PROJECT).UZE size

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../videoModeUzeOS/videoModeUzeOS.s ../videoModeUzeOS/color5_scanline.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $(KERNEL_DIR)/uzeboxVideoEngineCore.s -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -fno-lto -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c ../videoModeUzeOS/videoModeUzeOS.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerUOSBuffered.o: ../scanlineMixer/soundMixerUOSBuffered.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

audio_buffered.o: ../audio_buffered.c ../uos_audio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c ../uos_spi.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

pff.o: $(KERNEL_DIR)/petitfatfs/pff.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

main.o: ../main.c ../atom_io_vm_gen.h ../atom_assets.h ../uos_spi.h ../uos_audio.h ../font5x7.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

$(PROJECT).UZE: $(PROJECT).hex ../gameinfo.properties
	$(PACKROM) $(PROJECT).hex $(PROJECT).UZE ../gameinfo.properties

size: $(TARGET)
	avr-size -C --mcu=$(MCU) $(TARGET)

clean:
	rm -rf $(OBJECTS) $(PROJECT).elf $(PROJECT).hex $(PROJECT).UZE $(PROJECT).map *.d

-include $(wildcard *.d)
