###############################################################################
# Makefile for RoadDemo: a pseudo 3D road in a custom span video mode
###############################################################################

GAME = RoadDemo
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO = ../gameinfo.properties
## Inside uzebox-master the kernel and packrom are the repository's. The
## source release is standalone: it has ../kernel and builds packrom from
## ../tools/packrom.cpp
ifneq ($(wildcard ../kernel/uzeboxCore.c),)
KERNEL_DIR ?= ../kernel
UZEBIN_DIR ?= ../build/host
PACKROM_SRC = ../tools/packrom.cpp
else
KERNEL_DIR ?= ../../../kernel
UZEBIN_DIR ?= ../../../bin
endif
PYTHON ?= python3

## Kernel settings: video mode 0 is the custom mode in ../videoMode
KERNEL_OPTIONS  = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=videoMode -DINTRO_LOGO=0
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0 -DMUSIC_VSYNC_PROCESS=0
## Uzenet online play: the UART is serviced by the sound mixer on every line(half duplex).
## The mixer is a generated copy that pauses the ESP while the receive ring is full
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=32 -DUART_TX_BUFFER_SIZE=16
NETWORK_VENDOR = ../network/vendor
NETWORK_MIXER = network-kernel/uzeboxSoundEngineCore.s

## Compile options
COMMON = -mmcu=$(MCU)
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)
## the per-frame road build is the time-critical code
GAME_CFLAGS = -O3

ASMFLAGS = $(COMMON) $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON) -Wl,-Map=$(GAME).map -Wl,-gc-sections

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o $(GAME).o rows.o car.o ai.o spiram.o un_minimal.o un_pad.o
INCLUDES = -I"$(KERNEL_DIR)" -I".." -I"$(NETWORK_VENDOR)"

## Build
all: $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

../data/data.inc: ../tools/make_data.py
	$(PYTHON) ../tools/make_data.py

## Kernel(the video mode is assembled inside uzeboxVideoEngineCore.s)
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../videoMode/videoMode.S ../videoMode/videoMode.def.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

$(NETWORK_MIXER): ../tools/prepare_network_mixer.py $(KERNEL_DIR)/uzeboxSoundEngineCore.s $(KERNEL_DIR)/soundMixerInline.s
	$(PYTHON) ../tools/prepare_network_mixer.py $(KERNEL_DIR) network-kernel

uzeboxSoundEngineCore.o: $(NETWORK_MIXER)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

%.o: $(KERNEL_DIR)/%.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

%.o: $(KERNEL_DIR)/%.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

## Game
$(GAME).o: ../$(GAME).c ../data/data.inc ../data/track.inc ../car.h ../ai.h ../network/roaddemo_net.inc ../videoMode/videoMode.def.h
	$(CC) $(INCLUDES) $(CFLAGS) $(GAME_CFLAGS) -c $<

## Uzenet client(vendored, see ../network/vendor/provenance.json)
un_minimal.o: $(NETWORK_VENDOR)/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

un_pad.o: $(NETWORK_VENDOR)/un_pad.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

## Race cars: physics and opponents(from RCF1)
car.o: ../car.c ../car.h ../data/track.h
	$(CC) $(INCLUDES) $(CFLAGS) -O2 -c $<

ai.o: ../ai.c ../ai.h ../car.h ../data/track.h
	$(CC) $(INCLUDES) $(CFLAGS) -O2 -c $<

rows.o: ../rows.S ../videoMode/videoMode.def.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

ifdef PACKROM_SRC
$(UZEBIN_DIR)/packrom: $(PACKROM_SRC)
	@mkdir -p "$(UZEBIN_DIR)"
	$(CXX) -O2 -DLINUX $< -o $@

%.uze: %.hex $(INFO) $(UZEBIN_DIR)/packrom
	$(UZEBIN_DIR)/packrom $< $@ $(INFO)
else
%.uze: %.hex $(INFO)
	$(UZEBIN_DIR)/packrom $< $@ $(INFO)
endif

.PHONY: all clean size
size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

clean:
	-rm -rf $(OBJECTS) $(GAME).elf $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).map $(GAME).uze dep/* network-kernel

-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
