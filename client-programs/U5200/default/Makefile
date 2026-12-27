PROJECT = U5200
GAME = U5200
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO=../gameinfo.properties
UZEBIN_DIR = /home/datastream/dev/uzebox-master/bin/

KERNEL_DIR = ../kernel
PFF_DIR = ../kernel/petitfatfs
MIXER_DIR = ../scanlineMixer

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

COMMON = -mmcu=$(MCU)
CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fdata-sections -flto
CFLAGS += -MD -MP $(KERNEL_OPTIONS) -mcall-prologues

ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -Os -flto -mcall-prologues -Wl,-Map=$(GAME).map -Wl,-gc-sections
INCLUDES = -I"$(KERNEL_DIR)" -I"$(PFF_DIR)" -I".." -I"$(MIXER_DIR)"

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o spiram.o \
          soundMixerUOSBuffered.o audio_buffered.o uos_spi.o \
          pff.o diskio.o main.o

all: $(TARGET) $(GAME).hex $(GAME).UZE size

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -fno-lto -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerUOSBuffered.o: $(MIXER_DIR)/soundMixerUOSBuffered.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

audio_buffered.o: ../audio_buffered.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

pff.o: $(PFF_DIR)/pff.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

diskio.o: $(PFF_DIR)/diskio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

main.o: ../main.c ../a5200_io_vm_gen.h ../a5200_os_gen.h ../videoMode2600/videoMode2600.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex -R .eeprom $< $@

%.UZE: $(GAME).hex
	$(UZEBIN_DIR)packrom $(GAME).hex $@ $(INFO)

size: ${TARGET}
	@avr-size -C --mcu=${MCU} ${TARGET}

clean:
	-rm -rf $(OBJECTS) $(GAME).elf $(GAME).hex $(GAME).UZE $(GAME).map *.d

# Rebuild vendored protocol changes and package metadata/payload updates.
main.o: $(wildcard ../coproc/*.h)
$(GAME).UZE: $(INFO) ../runtime-data.bin
