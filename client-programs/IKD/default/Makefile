####################
# Makefile for IKD #
####################

## General Flags
PROJECT = IKD
GAME= IKD
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
PYTHON ?= python3
INFO=../gameinfo.properties
UZEBIN_DIR = ../../../bin
IKD_ROM_BUILD ?= 2026122301

## Escape spaces in mixer path (due to custom sounds.inc)
EMPTY:=
SPACE:= $(EMPTY) $(EMPTY)
SPACE_ESC:= \\$(SPACE)
MIX_PATH:= $(realpath ../data/sounds.inc)
MIX_PATH_ESC:= $(subst $(SPACE),$(SPACE_ESC),$(MIX_PATH))

## Kernel settings
KERNEL_DIR = ../../../kernel
KERNEL_OPTIONS = -DVIDEO_MODE=3 -DINTRO_LOGO=0 -DSCROLLING=0
KERNEL_OPTIONS += -DMAX_SPRITES=8 -DRAM_TILES_COUNT=20 -DSCREEN_TILES_V=27 -DFIRST_RENDER_LINE=24 -DOVERLAY_LINES=0 -DMAP_COMPRESSION=1
KERNEL_OPTIONS += -DMUSIC_ENGINE=STREAM -DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=1 -DMIXER_WAVES=\"$(MIX_PATH_ESC)\"
# UART=2 (28-cycle half-duplex) keeps Mode 3 + 5-channel inline audio inside the 225-cycle HSYNC budget.
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16 -DIKD_ROM_BUILD=$(IKD_ROM_BUILD)UL

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections
##LDFLAGS += -Wl,--section-start,.noinit=0x800100 -Wl,--section-start,.data=0x800500

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fno-toplevel-reorder
CFLAGS += -fdata-sections -ffreestanding -fomit-frame-pointer -fmerge-all-constants
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)


## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings


## Objects that must be built in order to link
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o \
          ikd_net.o un_minimal.o un_wire.o $(GAME).o

## Objects explicitly added by the user
LINKONLYOBJECTS =

## Include Directories
INCLUDES = -I"$(KERNEL_DIR)" -I. -I../network

## Resources
RESOURCES = ../data/commando-uncompressed.inc ../data/music-compressed.inc ../data/tileset.inc
NET_GENERATED = network_sound.s ikd_net_compat.h

## Build
all: $(RESOURCES) $(NET_GENERATED) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size


## Rebuild graphics resources
../data/tileset.inc: ../data/tileset.png ../data/tileset.xml
	$(UZEBIN_DIR)/gconvert ../data/tileset.xml

## Rebuild music resources
../data/commando-uncompressed.inc: ../data/commando.mid
	$(UZEBIN_DIR)/midiconv -f 8 ../data/commando.mid ../data/commando-uncompressed.inc -vcommando_uncompressed

../data/music-compressed.inc: ../data/commando-uncompressed.inc ../data/music-compress.cfg
	$(UZEBIN_DIR)/mconvert ../data/music-compress.cfg

## Generate cycle-neutral PA7 UART2 mixer and compatibility ID without touching shared kernel files
.ikd-net-stamp: ../tools/build_uzenet.py ../IKD.c ../network/ikd_net.c ../network/ikd_net.h \
                ../network/un_minimal.c ../network/un_minimal.h ../network/un_wire.c ../network/un_wire.h \
                ../network/un_diagnostics.h ../network/un_cancel.h ../network/uzenet_rom_identity.h ../data/tileset.xml Makefile
	$(PYTHON) ../tools/build_uzenet.py --kernel $(KERNEL_DIR) --output . --settings '$(KERNEL_OPTIONS)'
	@touch $@

network_sound.s ikd_net_compat.h: .ikd-net-stamp ;

## Compile Kernel files
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

uzeboxSoundEngineCore.o: network_sound.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

## Compile Uzenet UART-v4 sources
ikd_net.o: ../network/ikd_net.c ../network/ikd_net.h ikd_net_compat.h ../network/un_minimal.h ../network/un_wire.h ../network/un_cancel.h ../network/uzenet_rom_identity.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

un_minimal.o: ../network/un_minimal.c ../network/un_minimal.h ../network/un_wire.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

un_wire.o: ../network/un_wire.c ../network/un_wire.h ../network/un_diagnostics.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

## Compile game sources
$(GAME).o: ../IKD.c ../network/ikd_net.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<
	
##Link
$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: $(TARGET)
	-$(UZEBIN_DIR)/packrom $(GAME).hex $@ $(INFO)

UNAME := $(shell sh -c 'uname -s 2>/dev/null || echo not')

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}

## Clean target
.PHONY: clean
clean:
	-rm -rf $(OBJECTS) $(GAME).* dep/* *.uze network_sound.s ikd_net_compat.h .ikd-net-stamp


## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
