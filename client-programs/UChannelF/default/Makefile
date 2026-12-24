###############################################################################
# Makefile for UChannelF — Fairchild Channel F (1976) Emulator for Uzebox
###############################################################################
PROJECT = UChannelF
GAME    = UChannelF
MCU     = atmega644
TARGET  = $(GAME).elf
CC      = avr-gcc
INFO    = ../gameinfo.properties
UZEBIN_DIR = /home/datastream/dev/uzebox-master/bin/
KERNEL_DIR = ../kernel

INCLUDES = -I"$(KERNEL_DIR)" -I"$(KERNEL_DIR)/petitfatfs" -I".." -I"../scanlineMixer"

KERNEL_OPTIONS  = -DUOS_REMOTE=0 -DUOS_COPROC=1 -DUOS_VIDEO_TEST=0 -DUOS_GUI=0
KERNEL_OPTIONS += -DVIDEO_MODE=0 -DINTRO_LOGO=0 -DCENTER_ADJUSTMENT=0
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC -DCUSTOM_SOUND_MIXER=1
KERNEL_OPTIONS += -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=167 -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DUART=0 -DRAM_TILES_COUNT=0 -DMAX_SPRITES=0
KERNEL_OPTIONS += -DNO_EEPROM=1 -DNO_EXT_JOYPAD=1 -DNO_SOFT_RESET=1
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0
KERNEL_OPTIONS += -DUZEOS_SPI_ARBITER=1
KERNEL_OPTIONS += -DPF_USE_DIR=1 -DPF_USE_LSEEK=1

COMMON = -mmcu=$(MCU)
CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fdata-sections -flto
CFLAGS += -MD -MP $(KERNEL_OPTIONS) -mcall-prologues $(EXTRA_CFLAGS)
ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -Os -flto -mcall-prologues -Wl,-Map=$(GAME).map -Wl,-gc-sections

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o spiram.o \
          soundMixerUOSBuffered.o audio_buffered.o uos_spi.o pff.o diskio.o main.o

all: $(TARGET) $(GAME).hex $(GAME).UZE size

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -fno-lto -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerUOSBuffered.o: ../scanlineMixer/soundMixerUOSBuffered.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

audio_buffered.o: ../audio_buffered.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

pff.o: $(KERNEL_DIR)/petitfatfs/pff.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

main.o: ../main.c ../channelf_vm_gen.h ../cf_bios_gen.h ../videoMode2600/videoMode2600.h ../videoMode2600/videoMode2600.c ../videoMode2600/videoMode2600.s
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

%.hex: $(TARGET)
	avr-objcopy -O ihex -R .eeprom $< $@

%.UZE: %.hex
	$(UZEBIN_DIR)packrom $< $@ $(INFO)

size: $(TARGET)
	avr-size -C --mcu=$(MCU) $(TARGET)

clean:
	rm -rf $(OBJECTS) $(TARGET) $(GAME).hex $(GAME).UZE $(GAME).map *.d

-include $(wildcard *.d)
