###############################################################################
# Makefile for UG850 (Sharp PC-G850V / PC-G850VS / PC-G850S Native Z80 Emulator)
###############################################################################
PROJECT = UG850
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc
PACKROM ?= ../../FireFighter/build/host/packrom

KERNEL_DIR = ../kernel
VIDEO_MODE = 0

COMMON_FLAGS  = -mmcu=$(MCU) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char
COMMON_FLAGS += -ffunction-sections -fdata-sections -flto
COMMON_FLAGS += -MD -MP
COMMON_FLAGS += -DUOS_REMOTE=0 -DUOS_COPROC=1 -DUOS_VIDEO_TEST=0 -DUOS_GUI=0
COMMON_FLAGS += -DVIDEO_MODE=$(VIDEO_MODE) -DINTRO_LOGO=0 -DCENTER_ADJUSTMENT=0
COMMON_FLAGS += -DSOUND_MIXER=MIXER_TYPE_VSYNC -DCUSTOM_SOUND_MIXER=1
COMMON_FLAGS += -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DINCLUDE_DEFAULT_WAVES=0
COMMON_FLAGS += -DAUDIO_OUT_HSYNC_CYCLES=167 -DAUDIO_OUT_VSYNC_CYCLES=62
COMMON_FLAGS += -DUART=0 -DRAM_TILES_COUNT=0 -DMAX_SPRITES=0 -DNO_EEPROM=1
COMMON_FLAGS += -DNO_EXT_JOYPAD=1 -DNO_SOFT_RESET=1 -DCONTROLLERS_VSYNC_READ=0
COMMON_FLAGS += -DUZEOS_SPI_ARBITER=1
COMMON_FLAGS += -DPF_USE_DIR=1 -DPF_USE_LSEEK=1
COMMON_FLAGS += -mcall-prologues

INCLUDES = -I"$(KERNEL_DIR)" -I"$(KERNEL_DIR)/petitfatfs" -I".." -I"../scanlineMixer"

CFLAGS   = $(INCLUDES) $(COMMON_FLAGS)
ASFLAGS  = $(INCLUDES) $(COMMON_FLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS  = -mmcu=$(MCU) -Os -flto -mcall-prologues -Wl,-Map=$(PROJECT).map -Wl,-gc-sections

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o spiram.o \
          soundMixerUOSBuffered.o audio_buffered.o uos_spi.o pff.o diskio.o main.o

all: $(TARGET) $(PROJECT).hex $(PROJECT).UZE size

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(ASFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(CFLAGS) -fno-lto -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(ASFLAGS) -c $< -o $@

soundMixerUOSBuffered.o: ../scanlineMixer/soundMixerUOSBuffered.s
	$(CC) $(ASFLAGS) -c $< -o $@

audio_buffered.o: ../audio_buffered.c
	$(CC) $(CFLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c
	$(CC) $(CFLAGS) -c $< -o $@

pff.o: $(KERNEL_DIR)/petitfatfs/pff.c
	$(CC) $(CFLAGS) -c $< -o $@

diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c
	$(CC) $(CFLAGS) -c $< -o $@

main.o: ../main.c ../g850_io_vm_gen.h ../g850_os_gen.h ../videoMode2600/videoMode2600.h ../uos_spi.h ../uos_audio.h ../coproc/uzenet_coproc.h ../coproc/un_coproc_avr.h ../coproc/un_coproc_boot.h
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

$(PROJECT).hex: $(TARGET)
	avr-objcopy -O ihex -R .eeprom $< $@

$(PROJECT).UZE: $(PROJECT).hex ../gameinfo.properties
	$(PACKROM) $< $@ ../gameinfo.properties

size: $(TARGET)
	avr-size -C --mcu=$(MCU) $(TARGET)

clean:
	rm -rf $(OBJECTS) $(TARGET) $(PROJECT).hex $(PROJECT).UZE $(PROJECT).map *.d

-include $(wildcard *.d)
