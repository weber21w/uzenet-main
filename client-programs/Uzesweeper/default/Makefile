.DEFAULT_GOAL := all
# Standalone build: converted graphics and supplied PCE/VM assets are checked in.
## General Flags
PROJECT = uzesweeper
GAME = uzesweeper
MCU = atmega644
TARGET = uzesweeper.elf
CC = avr-gcc
INFO=../gameinfo.properties
UZEBIN_DIR ?= ../build/host
UZE_ROOT ?=
# The game performs one shared transaction across both controller ports so
# either port can be a pad or SNES/Super Mouse without the kernel mouse path.

## MIDI source -> raw midiconv -> compressed mconvert pipeline
# The recovered MIDI0 sources use inc2midi's exact grid: 225 BPM, PPQ 960,
# 60 MIDI ticks per original 60 Hz Uzebox frame.  midiconv factor 3.75 maps
# that representation back to one Uzebox frame per 60 source ticks.
UNAME := $(shell sh -c 'uname -s 2>/dev/null || echo not')
ifneq (,$(findstring MINGW,$(UNAME)))
OS_EXTENSION = .exe
endif
MIDICONV = $(UZEBIN_DIR)/midiconv$(OS_EXTENSION)
MCONVERT = $(UZEBIN_DIR)/mconvert$(OS_EXTENSION)
GCONVERT = $(UZEBIN_DIR)/gconvert$(OS_EXTENSION)
MUSIC_BUILD_DIR = ../data/.music
MCONVERT_CFG = ../data/music.mconvert.cfg
MUSIC_INC = ../data/music.inc
MIDICONV_FACTOR ?= 3.75
MIDI_SOURCES = ../data/AmericaSong.mid ../data/EgyptSong.mid ../data/ChinaSong.mid \
               ../data/SouthPoleSong.mid ../data/JapanSong.mid

## PNG-8 -> stock gconvert -> exact legacy graphics include pipeline
GRAPHICS_BUILD_DIR = ../data/.gfx
GRAPHICS_STAMP = $(GRAPHICS_BUILD_DIR)/.rebuilt
GRAPHICS_PNGS = ../data/sprites.gconvert.png ../data/tiles.gconvert.png ../data/title.gconvert.png
GRAPHICS_XMLS = ../data/sprites.gconvert.xml ../data/tiles.gconvert.xml ../data/title.gconvert.xml
GRAPHICS_TEMPLATES = ../data/graphics.template.inc ../data/title.template.inc
GRAPHICS_REPACK = ../tools/rebuild_graphics.py
GRAPHICS_OUTPUTS = ../data/graphics.inc ../data/grid.inc ../data/number.inc ../data/font.inc ../data/title.inc

## Kernel settings
KERNEL_DIR ?= ../kernel

## Escape spaces in mixer path (due to custom sounds.inc)
EMPTY:=
SPACE:= $(EMPTY) $(EMPTY)
SPACE_ESC:= \\$(SPACE)
MIX_PATH:= $(realpath ../data/sound/sounds.inc)
MIX_PATH_ESC:= $(subst $(SPACE),$(SPACE_ESC),$(MIX_PATH))

KERNEL_OPTIONS = -DVIDEO_MODE=3 -DINTRO_LOGO=0 -DSOUND_MIXER=3 -DNO_CHANNELS=1 -DCUSTOM_SOUND_MIXER=1
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=224 -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DRESOLUTION_EXT=1 -DVRAM_TILES_H=32 -DMAX_SPRITES=2 -DRAM_TILES_COUNT=9
KERNEL_OPTIONS += -DSNES_MOUSE=0 -DCONTROLLERS_VSYNC_READ=0 -DTRUE_RANDOM_GEN=0
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16
KERNEL_OPTIONS += -DUN_MINIMAL_BAUD_SWITCH=0 -DUN_MINIMAL_SNAPSHOT_RX=0
KERNEL_OPTIONS += -DPF_USE_DIR=1 -DPF_USE_LSEEK=1
NETWORK_DIR = ../network
NETWORK_VENDOR = $(NETWORK_DIR)/vendor
NETWORK_MIXER = network-kernel/uzeboxSoundEngineCore.s

## Demo settings
DEMO_OPTIONS = -DFORMAT_EEPROM=1

# Optional hardware protocol screen.  A normal build contains no diagnostic
# state or drawing code.  Use: make clean && make MOUSE_DIAGNOSTICS=1
MOUSE_DIAGNOSTICS ?= 0
ifeq ($(MOUSE_DIAGNOSTICS),1)
DEMO_OPTIONS += -DMOUSE_DIAGNOSTICS=1
endif

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)
CFLAGS += $(DEMO_OPTIONS)
CFLAGS += -mcall-prologues -mstrict-X -finline-limit=4 -fdata-sections -ffreestanding -fomit-frame-pointer -fmerge-all-constants -flto

## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections,--relax -flto -mstrict-X -finline-limit=4


## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings


## Objects that must be built in order to link
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o soundMixerPce.o pce_audio.o pce_driver.o pff.o diskio.o uzeboxVideoEngine.o main.o un_minimal.o un_pad.o

## Objects explicitly added by the user
LINKONLYOBJECTS =

## Include Directories
INCLUDES = -I"../kernel" -I"../pce_audio" -I"$(KERNEL_DIR)" -I"$(NETWORK_VENDOR)"

## Build
all: $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

## Host music tools and music assets.
# Tool checks are performed only when music.inc actually needs regeneration,
# so the checked-in compressed include can be used by a normal incremental
# build even if host tools have not yet been built.
.PHONY: music-tools music music-rebuild
music-tools:
	@mkdir -p "$(UZEBIN_DIR)"
	@if [ ! -f "$(MIDICONV)" ]; then \
		echo "Building host tool: midiconv"; \
		$(MAKE) -C $(UZE_ROOT)/tools/midiconv TARGDIR=$(abspath $(UZEBIN_DIR)); \
	fi
	@if [ ! -f "$(MCONVERT)" ]; then \
		echo "Building host tool: mconvert"; \
		$(MAKE) -C $(UZE_ROOT)/tools/mconvert BIN_DIR=$(abspath $(UZEBIN_DIR)); \
	fi

## Note-off switches are deliberately omitted: the original raw Uzesweeper
## streams had no note-off events; inc2midi inserted cleanup offs in the
## reconstructed MIDI files and midiconv's default drops them again.
$(MUSIC_INC): $(MIDI_SOURCES) $(MCONVERT_CFG)
	$(MAKE) music-tools
	@mkdir -p $(MUSIC_BUILD_DIR)
	$(MIDICONV) -f $(MIDICONV_FACTOR) -v midisong ../data/AmericaSong.mid $(MUSIC_BUILD_DIR)/AmericaSong.inc
	$(MIDICONV) -f $(MIDICONV_FACTOR) -v midisong ../data/EgyptSong.mid $(MUSIC_BUILD_DIR)/EgyptSong.inc
	$(MIDICONV) -f $(MIDICONV_FACTOR) -v midisong ../data/ChinaSong.mid $(MUSIC_BUILD_DIR)/ChinaSong.inc
	$(MIDICONV) -f $(MIDICONV_FACTOR) -v midisong ../data/SouthPoleSong.mid $(MUSIC_BUILD_DIR)/SouthPoleSong.inc
	$(MIDICONV) -f $(MIDICONV_FACTOR) -v midisong ../data/JapanSong.mid $(MUSIC_BUILD_DIR)/JapanSong.inc
	$(MCONVERT) $(MCONVERT_CFG)

music: $(MUSIC_INC)

music-rebuild:
	-rm -rf $(MUSIC_BUILD_DIR) $(MUSIC_INC)
	$(MAKE) music

## Host graphics tool and graphics assets.
.PHONY: graphics-tools graphics graphics-rebuild
graphics-tools:
	@mkdir -p "$(UZEBIN_DIR)"
	@if [ ! -f "$(GCONVERT)" ]; then \
		echo "Building host tool: gconvert"; \
		$(MAKE) -C $(UZE_ROOT)/tools/gconvert release DEST_DIR=$(abspath $(UZEBIN_DIR)); \
	fi

$(GRAPHICS_STAMP): $(GRAPHICS_PNGS) $(GRAPHICS_XMLS) $(GRAPHICS_TEMPLATES) $(GRAPHICS_REPACK)
	$(MAKE) graphics-tools
	@mkdir -p $(GRAPHICS_BUILD_DIR)
	$(GCONVERT) ../data/sprites.gconvert.xml
	$(GCONVERT) ../data/tiles.gconvert.xml
	$(GCONVERT) ../data/title.gconvert.xml
	python3 $(GRAPHICS_REPACK) --data-dir ../data
	@touch $@

graphics: $(GRAPHICS_STAMP)

graphics-rebuild:
	-rm -rf $(GRAPHICS_BUILD_DIR) $(GRAPHICS_OUTPUTS)
	$(MAKE) graphics

## Compile Kernel files
uzeboxVideoEngineCore.o: ../kernel/uzeboxVideoEngineCore.s ../kernel/videoMode3/videoMode3core.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

$(NETWORK_MIXER): ../tools/prepare_network_mixer.py $(KERNEL_DIR)/uzeboxSoundEngineCore.s $(KERNEL_DIR)/soundMixerInline.s
	python3 ../tools/prepare_network_mixer.py $(KERNEL_DIR) network-kernel

uzeboxSoundEngineCore.o: $(NETWORK_MIXER)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

un_minimal.o: $(NETWORK_VENDOR)/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

un_pad.o: $(NETWORK_VENDOR)/un_pad.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

## Compile game sources
main.o: ../main.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

##Link
$(TARGET): $(OBJECTS)
	 $(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS)  $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

# The PCE bank and optional VM are concatenated by packrom into one UZE.
# Both audio backends read that same file; no loose SD assets are required.
$(GAME).assets: $(TARGET) ../tools/package_assets.py $(wildcard ../pce_audio/*.bin) ../pce_audio/pce_coproc_vm.h
	python3 ../tools/package_assets.py $(TARGET) $@

$(UZEBIN_DIR)/packrom: ../tools/packrom.cpp
	@mkdir -p "$(UZEBIN_DIR)"
	$(CXX) -O2 -DLINUX $< -o $@

$(GAME).uze: $(GAME).hex $(INFO) $(GAME).assets $(UZEBIN_DIR)/packrom
	$(UZEBIN_DIR)/packrom $(GAME).hex $@ $(INFO)

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}

## Clean target
.PHONY: clean
clean:
	-rm -rf $(OBJECTS) $(GAME).elf dep/* $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze $(GAME).map $(GAME).assets network-kernel


## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)


$(OBJECTS): Makefile
soundMixerPce.o: ../pce_audio/soundMixerPce.s ../pce_audio/pce_waves_avr.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
pce_audio.o: ../pce_audio/pce_audio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
pce_driver.o: ../pce_audio/pce_driver.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
pff.o: $(KERNEL_DIR)/petitfatfs/pff.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
