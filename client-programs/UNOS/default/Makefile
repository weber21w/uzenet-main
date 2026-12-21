.DEFAULT_GOAL := all
###############################################################################
# UzenetOS (UNOS) — 288x216 4+4 Split-Palette ESP8266 Coprocessor Desktop OS
###############################################################################
PROJECT = UNOS
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc

# Sibling Uzebox SDK supplies packrom; the UNOS kernel is bundled below.
UZEBOX_ROOT ?= ../../../../uzebox-master
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin/
PACKROM ?= $(patsubst %/,%,$(UZEBIN_DIR))/packrom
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

INCLUDES = -I"$(KERNEL_DIR)" -I".." -I"../scanlineMixer" -I"../input"

CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections -flto -MD -MP
CFLAGS += $(KERNEL_OPTIONS) -mcall-prologues

ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -Os -flto -mcall-prologues -Wl,-Map=$(PROJECT).map -Wl,-gc-sections
HEX_FLASH_FLAGS = -R .eeprom

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o \
	bootlib_min.o spiram.o soundMixerUOSBuffered.o audio_buffered.o \
	uos_spi.o uos_gfx.o uos_input.o uos_ps2.o cursor.o main.o

all: $(TARGET) $(PROJECT).hex $(PROJECT).UZE size

../videoModeUzeOS/color5_scanline.inc: ../tools/gen_color5_scanline.py
	python3 ../tools/gen_color5_scanline.py

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../videoModeUzeOS/videoModeUzeOS.s ../videoModeUzeOS/color5_scanline.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $(KERNEL_DIR)/uzeboxVideoEngineCore.s -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -fno-lto -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c ../videoModeUzeOS/videoModeUzeOS.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

bootlib_min.o: $(KERNEL_DIR)/bootlib_min.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerUOSBuffered.o: ../scanlineMixer/soundMixerUOSBuffered.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

audio_buffered.o: ../audio_buffered.c ../uos_audio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c ../uos_spi.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_gfx.o: ../gfx/uos_gfx.c ../gfx/uos_gfx.h ../gfx/font5x7.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_input.o: ../input/uos_input.c ../input/uos_input.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_ps2.o: ../input/uos_ps2.c ../input/uos_ps2.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

radio_adpcm.o: ../audio/radio_adpcm.c ../audio/radio_adpcm.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

cursor.o: ../cursor.c ../cursor.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

main.o: ../main.c ../coproc_apps.inc ../unos_storage.inc ../unos_paint.inc ../unos_extras.inc ../unos_uapp.inc ../unos_fs.inc ../unos_net.inc ../uos_spi.h ../uos_audio.h ../gfx/uos_gfx.h ../input/uos_input.h ../input/uos_ps2.h ../cursor.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

$(PROJECT).UZE: $(PROJECT).hex ../gameinfo.properties
	$(PACKROM) $(PROJECT).hex $@ ../gameinfo.properties

size: $(TARGET)
	avr-size -C --mcu=$(MCU) $(TARGET)

check: ../videoModeUzeOS/color5_scanline.inc
	python3 ../tools/check_color5_video.py

clean:
	rm -rf $(OBJECTS) $(OBJECTS:.o=.d) $(TARGET) $(PROJECT).hex $(PROJECT).UZE $(PROJECT).uze $(PROJECT)-program.uze $(PROJECT).lss $(PROJECT).map dep

-include $(wildcard *.d)
.PHONY: all size check clean
