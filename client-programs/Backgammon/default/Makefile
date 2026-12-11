###############################################################################
# Makefile for the project Backgammon
###############################################################################

## General Flags
PROJECT = Backgammon
GAME = Backgammon
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO=../gameinfo.properties
UZEBIN_DIR = ../../../bin
PYTHON ?= python3
ifeq ($(OS),Windows_NT)
PACKROM ?= ../../../tools/packrom/packrom.exe
else
PACKROM ?= $(UZEBIN_DIR)/packrom
endif

## Kernel settings
KERNEL_DIR = ../../../kernel

## Escape spaces in mixer path (due to custom sounds.inc)
EMPTY:=
SPACE:= $(EMPTY) $(EMPTY)
SPACE_ESC:= \\$(SPACE)
MIX_PATH:= $(realpath ../data/sounds.inc)
MIX_PATH_ESC:= $(subst $(SPACE),$(SPACE_ESC),$(MIX_PATH))

KERNEL_OPTIONS  = -DVIDEO_MODE=3 -DRESOLUTION_EXT=1 -DVRAM_TILES_H=32 -DSCREEN_TILES_V=28 -DFIRST_RENDER_LINE=20
KERNEL_OPTIONS += -DRAM_TILES_COUNT=8 -DINTRO_LOGO=0 -DTRANSLUCENT_COLOR=0xCC -DTRUE_RANDOM_GEN=1 -DSNES_MOUSE=0 -DCONTROLLERS_VSYNC_READ=0
KERNEL_OPTIONS += -DRTLIST_ENABLE=0 -DSPRITES_AUTO_PROCESS=1 -DSPRITES_VSYNC_PROCESS=1 #-DSPRITES_ENABLED=0
KERNEL_OPTIONS += -DMUSIC_ENGINE=STREAM -DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=128 -DUART_TX_BUFFER_SIZE=2

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fno-toplevel-reorder
CFLAGS += -ffreestanding
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d 
CFLAGS += $(KERNEL_OPTIONS)


## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map 
LDFLAGS += -Wl,-gc-sections 


## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings


## Objects that must be built in order to link
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o $(GAME).o rules.o bg_net.o uzenet_boot_client.o

## Objects explicitly added by the user
LINKONLYOBJECTS = 

## Include Directories
INCLUDES = -I"$(KERNEL_DIR)" 

#SFX_FILES = ../data/pcm/egg.raw ../data/pcm/flap.raw ../data/pcm/lava.raw ../data/pcm/life.raw
#SFX_FILES += ../data/pcm/pterodactyl.raw ../data/pcm/skid.raw ../data/pcm/start.raw ../data/pcm/thunk.raw

## Resources
GFX_RESOURCES = ../data/graphics.inc
#SFX_RESOURCES = ../data/sfx-compressed.inc

RESOURCES = $(GFX_RESOURCES) $(SFX_RESOURCES)

## Build
all: $(RESOURCES) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze FNBACKGM.UZE size

FNBACKGM.UZE: $(GAME).uze
	cp $< $@

../data/graphics.inc: ../tools/generate_graphics.py ../Backgammon.c ../data/title.inc ../data/tiles.inc
	$(PYTHON) ../tools/generate_graphics.py

## Original converted artwork is a checked-in input to the compact atlas.

#../data/sprites.inc: ../data/png/sprites.png ../data/sprites.xml
#	$(UZEBIN_DIR)/gconvert ../data/sprites.xml

#../data/sfx-compressed.inc: ../data/adpcm.cfg $(SFX_FILES)
#	$(UZEBIN_DIR)/dconvert ../data/adpcm.cfg


## Compile Kernel files
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s Makefile
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s Makefile
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c Makefile
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c Makefile
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c Makefile
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

## Compile game sources
$(GAME).o: ../Backgammon.c ../Backgammon.h ../data/graphics.inc ../data/audio.inc Makefile
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

rules.o: ../rules.c ../Backgammon.h Makefile
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

bg_net.o: ../net/bg_net.c ../net/bg_net.h ../net/uzenet_boot_client.h Makefile
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_boot_client.o: ../net/uzenet_boot_client.c ../net/uzenet_boot_client.h Makefile
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

##Link
$(TARGET): $(OBJECTS)
	 $(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS)  $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: $(GAME).hex $(INFO)
	$(PACKROM) $(GAME).hex $@ $(INFO)

UNAME := $(shell sh -c 'uname -s 2>/dev/null || echo not')
AVRSIZEFLAGS := -A ${TARGET}
ifneq (,$(findstring MINGW,$(UNAME)))
AVRSIZEFLAGS := -C --mcu=${MCU} ${TARGET}
endif

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}

## Clean target
.PHONY: clean
clean:
	-rm -f $(OBJECTS) $(GAME).elf $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).map $(GAME).uze dep/*.d


## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)

