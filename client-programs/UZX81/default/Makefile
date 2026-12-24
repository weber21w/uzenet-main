PROJECT = UZX81
TARGET = UZX81.elf
MCU = atmega644

CC = avr-gcc
OBJCOPY = avr-objcopy
SIZE = avr-size
PACKROM = /home/datastream/dev/uzebox-master/bin/packrom

KERNEL_DIR = ../kernel
VIDEO_MODE_PATH = ../videoMode2600

KERNEL_OPTIONS  = -DUOS_REMOTE=0
KERNEL_OPTIONS += -DUOS_COPROC=1
KERNEL_OPTIONS += -DUOS_VIDEO_TEST=0
KERNEL_OPTIONS += -DUOS_GUI=0
KERNEL_OPTIONS += -DVIDEO_MODE=0
KERNEL_OPTIONS += -DINTRO_LOGO=0
KERNEL_OPTIONS += -DCENTER_ADJUSTMENT=0
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC
KERNEL_OPTIONS += -DCUSTOM_SOUND_MIXER=1
KERNEL_OPTIONS += -DNO_CHANNELS=1
KERNEL_OPTIONS += -DENABLE_MIXER=0
KERNEL_OPTIONS += -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=167
KERNEL_OPTIONS += -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DUART=0
KERNEL_OPTIONS += -DRAM_TILES_COUNT=0
KERNEL_OPTIONS += -DMAX_SPRITES=0
KERNEL_OPTIONS += -DNO_EEPROM=1
KERNEL_OPTIONS += -DNO_EXT_JOYPAD=1
KERNEL_OPTIONS += -DNO_SOFT_RESET=1
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0
KERNEL_OPTIONS += -DUZEOS_SPI_ARBITER=1
KERNEL_OPTIONS += -DPF_USE_DIR=1
KERNEL_OPTIONS += -DPF_USE_LSEEK=1

INCLUDES = -I"$(KERNEL_DIR)" -I"$(KERNEL_DIR)/petitfatfs" -I".." -I"../scanlineMixer"

CFLAGS = $(INCLUDES) -mmcu=$(MCU) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fdata-sections -flto -MD -MP $(KERNEL_OPTIONS) -mcall-prologues $(EXTRA_CFLAGS)
ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(CFLAGS) -Wl,-Map=$(PROJECT).map -Wl,-gc-sections

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o spiram.o \
          soundMixerUOSBuffered.o audio_buffered.o uos_spi.o pff.o diskio.o main.o

all: $(PROJECT).UZE size

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s $(VIDEO_MODE_PATH)/videoMode2600.s $(VIDEO_MODE_PATH)/color4bpp_scanline.inc
	$(CC) $(ASMFLAGS) -c $(KERNEL_DIR)/uzeboxVideoEngineCore.s -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(CFLAGS) -fno-lto -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c $(VIDEO_MODE_PATH)/videoMode2600.c
	$(CC) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(ASMFLAGS) -c $< -o $@

soundMixerUOSBuffered.o: ../scanlineMixer/soundMixerUOSBuffered.s
	$(CC) $(ASMFLAGS) -c $< -o $@

audio_buffered.o: ../audio_buffered.c
	$(CC) $(CFLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c
	$(CC) $(CFLAGS) -c $< -o $@

pff.o: $(KERNEL_DIR)/petitfatfs/pff.c
	$(CC) $(CFLAGS) -c $< -o $@

diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c
	$(CC) $(CFLAGS) -c $< -o $@

main.o: ../main.c ../zx81_io_vm_gen.h ../zx81_font.h ../zx81_rom.h
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) -mmcu=$(MCU) -Os -flto -mcall-prologues -Wl,-Map=$(PROJECT).map -Wl,-gc-sections $(OBJECTS) -o $@

$(PROJECT).hex: $(TARGET)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(PROJECT).UZE: $(PROJECT).hex ../gameinfo.properties
	$(PACKROM) $< $@ ../gameinfo.properties

size: $(TARGET)
	$(SIZE) -C --mcu=$(MCU) $(TARGET)

clean:
	rm -rf $(OBJECTS) $(TARGET) $(PROJECT).hex $(PROJECT).UZE $(PROJECT).map *.d

-include $(wildcard *.d)
