GAME = UStudioII
MCU  = atmega644
CC   = avr-gcc

UZEBOX_ROOT ?= /home/datastream/dev/uzebox-master
PACKROM     ?= $(UZEBOX_ROOT)/bin/packrom
KERNEL_DIR   = ../kernel
PFF_DIR      = $(KERNEL_DIR)/petitfatfs

KERNEL_OPTIONS  = -DUOS_REMOTE=0 -DUOS_COPROC=1 -DUOS_VIDEO_TEST=0 -DUOS_GUI=0
KERNEL_OPTIONS += -DVIDEO_MODE=0 -DINTRO_LOGO=0 -DCENTER_ADJUSTMENT=0
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC -DCUSTOM_SOUND_MIXER=1
KERNEL_OPTIONS += -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=167 -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DUART=0 -DRAM_TILES_COUNT=0 -DMAX_SPRITES=0
KERNEL_OPTIONS += -DNO_EEPROM=1 -DNO_EXT_JOYPAD=1 -DNO_SOFT_RESET=1
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0 -DUZEOS_SPI_ARBITER=1
KERNEL_OPTIONS += -DPF_USE_DIR=1 -DPF_USE_LSEEK=1
KERNEL_OPTIONS += -mcall-prologues

INCLUDES = -I"$(KERNEL_DIR)" -I"$(PFF_DIR)" -I".." -I"../scanlineMixer"

COMMON_FLAGS  = $(INCLUDES) -mmcu=$(MCU) -Wall -Wextra -gdwarf-2 -std=gnu99
COMMON_FLAGS += -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fdata-sections -flto
COMMON_FLAGS += -MD -MP $(KERNEL_OPTIONS) $(EXTRA_CFLAGS)

LDFLAGS = -mmcu=$(MCU) -Os -flto -mcall-prologues -Wl,-Map=$(GAME).map -Wl,-gc-sections

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o spiram.o \
          soundMixerUOSBuffered.o audio_buffered.o uos_spi.o pff.o diskio.o main.o

all: $(GAME).UZE size

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(COMMON_FLAGS) -x assembler-with-cpp -Wa,-gdwarf2 -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(COMMON_FLAGS) -fno-lto -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(COMMON_FLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(COMMON_FLAGS) -x assembler-with-cpp -Wa,-gdwarf2 -c $< -o $@

soundMixerUOSBuffered.o: ../scanlineMixer/soundMixerUOSBuffered.s
	$(CC) $(COMMON_FLAGS) -x assembler-with-cpp -Wa,-gdwarf2 -c $< -o $@

audio_buffered.o: ../audio_buffered.c
	$(CC) $(COMMON_FLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c
	$(CC) $(COMMON_FLAGS) -c $< -o $@

pff.o: $(PFF_DIR)/pff.c
	$(CC) $(COMMON_FLAGS) -c $< -o $@

diskio.o: $(PFF_DIR)/diskio.c
	$(CC) $(COMMON_FLAGS) -c $< -o $@

main.o: ../main.c ../studio2_vm_gen.h ../st2_bios_gen.h
	$(CC) $(COMMON_FLAGS) -c $< -o $@

$(GAME).elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

$(GAME).hex: $(GAME).elf
	avr-objcopy -O ihex -R .eeprom $< $@

$(GAME).UZE: $(GAME).hex ../gameinfo.properties
	$(PACKROM) $< $@ ../gameinfo.properties

size: $(GAME).elf
	avr-size -C --mcu=$(MCU) $<

clean:
	rm -rf $(OBJECTS) $(GAME).elf $(GAME).hex $(GAME).UZE $(GAME).map *.d

.PHONY: all clean size
