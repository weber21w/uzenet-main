.DEFAULT_GOAL := all
###############################################################################
# UzeNetWhiteBoard — Collaborative 16-Color Whiteboard + Multi-User Voice Chat
#   - 160x208 16-color 4bpp SPI-RAM display + 15.7 kHz buffered audio DAC
#   - ESP8266 Coprocessor GPU (PACKED_4BPP + DIRTY_RLE + FLOOD_FILL + GLYPH_RUN)
#   - Central Server over UMX1 (COPROC_CMD_UMX_IO): unlimited users + N-1 Voice
###############################################################################
PROJECT = UzeNetWhiteBoard
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc

KERNEL_DIR ?= ../kernel
PACKROM_PY ?= python3 ../tools/packrom.py

COMMON = -mmcu=$(MCU)
KERNEL_OPTIONS = -DUOS_REMOTE=0 -DUOS_COPROC=1
KERNEL_OPTIONS += -DUOS_VIDEO_TEST=0 -DUOS_GUI=0
KERNEL_OPTIONS += -DVIDEO_MODE=0 -DINTRO_LOGO=0 -DCENTER_ADJUSTMENT=0
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC -DCUSTOM_SOUND_MIXER=1
KERNEL_OPTIONS += -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=167 -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DUART=0 -DRAM_TILES_COUNT=0 -DMAX_SPRITES=0
KERNEL_OPTIONS += -DNO_EEPROM=1 -DNO_EXT_JOYPAD=1 -DNO_SOFT_RESET=1
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0 -DUZEOS_SPI_ARBITER=1

EXTRA_CFLAGS ?=
INCLUDES = -I"$(KERNEL_DIR)" -I".." -I"../scanlineMixer" -I"../coproc"

CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections -flto -MD -MP
CFLAGS += $(KERNEL_OPTIONS) -mcall-prologues $(EXTRA_CFLAGS)

ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -Os -flto -mcall-prologues -Wl,-Map=$(PROJECT).map -Wl,-gc-sections
HEX_FLASH_FLAGS = -R .eeprom

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o \
	spiram.o soundMixerUOSBuffered.o audio_buffered.o uos_spi.o main.o

all: $(TARGET) $(PROJECT).hex $(PROJECT).UZE size

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../videoModeWB/videoModeWB.s ../videoModeWB/color4bpp_scanline.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $(KERNEL_DIR)/uzeboxVideoEngineCore.s -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -fno-lto -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c ../videoModeWB/videoModeWB.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerUOSBuffered.o: ../scanlineMixer/soundMixerUOSBuffered.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

audio_buffered.o: ../audio_buffered.c ../uos_audio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c ../uos_spi.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

main.o: ../main.c ../wb_protocol.h ../uos_spi.h ../uos_audio.h ../font5x7.inc ../videoModeWB/wb_display.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

$(PROJECT).UZE: $(PROJECT).hex ../gameinfo.properties
	$(PACKROM_PY) $(PROJECT).hex $(PROJECT).UZE ../gameinfo.properties

size: $(TARGET)
	avr-size -C --mcu=$(MCU) $(TARGET)

clean:
	rm -rf $(OBJECTS) $(PROJECT).elf $(PROJECT).hex $(PROJECT).UZE $(PROJECT).map *.d

-include $(wildcard *.d)
