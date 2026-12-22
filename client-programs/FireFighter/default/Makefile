###############################################################################
# Makefile for FireFighter
###############################################################################

GAME = FireFighter
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO = ../gameinfo.properties
## Standalone build: the kernel is in ../kernel and packrom is built from
## ../tools/packrom.cpp. The generated data/*.inc files are checked in;
## make REBUILD_ASSETS=1 GCONVERT=/path/to/gconvert to remake them
UZEBIN_DIR ?= ../build/host
KERNEL_DIR ?= ../kernel
GCONVERT ?= gconvert
PYTHON ?= python3

## Kernel settings
KERNEL_OPTIONS  = -DVIDEO_MODE=1 -DINTRO_LOGO=0 -DMODE1_FAST_VSYNC=1
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DNO_CHAN_EXPRESSION=1 -DNO_PC_TREMOLO=1 -DNO_PC_SLIDE=1 -DNO_PC_LOOP=1
## 26 tile rows instead of 28: 16 fewer lines to draw leaves more CPU time per frame.
## The first line moves down 8 to keep the picture centered
KERNEL_OPTIONS += -DSCREEN_TILES_V=26 -DVRAM_TILES_V=26 -DFIRST_RENDER_LINE=28
## Uzenet online play: the UART is serviced by the sound mixer on every line(half duplex).
## The mixer is a generated copy that pauses the ESP while the receive ring is full
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16
NETWORK_VENDOR = ../network/vendor
NETWORK_MIXER = network-kernel/uzeboxSoundEngineCore.s

## Compile options
COMMON = -mmcu=$(MCU)
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += -mcall-prologues
CFLAGS += $(KERNEL_OPTIONS)

ASMFLAGS = $(COMMON) $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON) -Wl,-Map=$(GAME).map -Wl,-gc-sections -Wl,--relax

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o $(GAME).o un_minimal.o
INCLUDES = -I"$(KERNEL_DIR)" -I"$(NETWORK_VENDOR)"

## Generated assets(they are kept in data/, so Python and Pillow are only needed after changing the art or levels)
GRAPHICS = ../data/graphics.inc ../data/title.inc

## Build
all: $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

ifeq ($(REBUILD_ASSETS),1)
../data/gfx.png: ../data/tiles.png ../tools/make_assets.py $(wildcard ../levels/*.txt)
	$(PYTHON) ../tools/make_assets.py

../data/graphics.inc: ../data/gfx.png ../data/gconvert.xml
	$(GCONVERT) ../data/gconvert.xml

../data/title.inc: ../data/gfx.png ../data/gconvert-title.xml
	$(GCONVERT) ../data/gconvert-title.xml
endif

$(UZEBIN_DIR)/packrom: ../tools/packrom.cpp
	@mkdir -p "$(UZEBIN_DIR)"
	$(CXX) -O2 -DLINUX $< -o $@

## Kernel
$(NETWORK_MIXER): ../tools/prepare_network_mixer.py $(KERNEL_DIR)/uzeboxSoundEngineCore.s $(KERNEL_DIR)/soundMixerInline.s
	$(PYTHON) ../tools/prepare_network_mixer.py $(KERNEL_DIR) network-kernel

uzeboxSoundEngineCore.o: $(NETWORK_MIXER)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

%.o: $(KERNEL_DIR)/%.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

%.o: $(KERNEL_DIR)/%.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

## Uzenet client(vendored, see ../network/vendor/provenance.json)
un_minimal.o: $(NETWORK_VENDOR)/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

## Game
$(GAME).o: ../$(GAME).c ../network/firefighter_net.inc $(GRAPHICS)
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: %.hex $(INFO) $(UZEBIN_DIR)/packrom
	$(UZEBIN_DIR)/packrom $< $@ $(INFO)

.PHONY: all clean size
size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

clean:
	-rm -rf $(OBJECTS) $(GAME).elf $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).map $(GAME).uze dep/* network-kernel

-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
