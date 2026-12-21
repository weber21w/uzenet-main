###############################################################################
# Makefile for Catacombs Of The Damned
###############################################################################

## General Flags
PROJECT = CatacombsOfTheDamned
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc
OBJCOPY = avr-objcopy
OBJDUMP = avr-objdump
SIZE = avr-size

# Match the normal Uzebox build layout: plain "make" builds both distributable
# ROM variants directly in default/. "make standard" and "make ex" remain
# available when only one variant is wanted.
.DEFAULT_GOAL := variants

# The normal build remains self-contained and can opportunistically use one
# 64 KiB SPI-RAM page for whole-level renderer PVS acceleration.
# The EX build retains UzeNet, requires SPI RAM, and loads its compressed song
# from CATACMBS.DAT on the SD card.
BUILD_EX ?= 0
WITH_SPI_VIDEO ?= 0
ifeq ($(WITH_SPI_VIDEO),1)
ifneq ($(BUILD_EX),1)
$(error WITH_SPI_VIDEO requires BUILD_EX=1)
endif
endif
ifeq ($(BUILD_EX),1)
ROMNAME = CATACMEX
INFO = ../gameinfo-ex.properties
else
ROMNAME = CATACMBS
INFO = ../gameinfo.properties
endif

## Escape spaces in mixer path (due to custom sounds.inc)
EMPTY:=
SPACE:= $(EMPTY) $(EMPTY)
SPACE_ESC:= \\$(SPACE)
MIX_PATH:= $(realpath ../Generated/sounds.inc)
MIX_PATH_ESC:= $(subst $(SPACE),$(SPACE_ESC),$(MIX_PATH))

## Feature settings needed by both kernel and game options
WITH_UZENET ?= 0
# Same shared UART v4 transport used by demos/SFA2. Override for another checkout.
UZENET_FIRMWARE ?= ../../../custom-firmware
EXTERNAL_MUSIC ?= 0
WITH_SPI_PVS ?= 1
VM23_ENABLE_TEXT ?= 0
EX_COMPACT_PROJECTION_LUT ?= 0

ifeq ($(BUILD_EX),1)
override WITH_UZENET := 1
override EXTERNAL_MUSIC := 1
override EX_COMPACT_PROJECTION_LUT := 1
endif

SPI_RAM_ENABLED := 0
ifneq ($(filter 1,$(WITH_UZENET) $(EXTERNAL_MUSIC) $(WITH_SPI_PVS)),)
SPI_RAM_ENABLED := 1
endif

## Kernel settings
KERNEL_DIR = ../../../kernel
UZEBIN_DIR = ../../../bin
KERNEL_OPTIONS  = -DVIDEO_MODE=23 -DSOUND_MIXER=1 -DMUSIC_ENGINE=STREAM -DSOUND_CHANNEL_5_ENABLE=1 -DINTRO_LOGO=0 -DTRUE_RANDOM_GEN=1
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16 -DMIXER_WAVES=\"$(MIX_PATH_ESC)\"
KERNEL_OPTIONS += -DSPI_RAM=$(SPI_RAM_ENABLED) -DVM23_ENABLE_TEXT=$(VM23_ENABLE_TEXT)
# Catacombs owns the SNES controller bus and polls it in foreground with the
# UzeVBP/Hyperkin-compatible cadence. Never let the kernel poll it at VSync.
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0
KERNEL_OPTIONS += -DWITH_SPI_VIDEO=$(WITH_SPI_VIDEO)
ifeq ($(EXTERNAL_MUSIC),1)
ifeq ($(WITH_SPI_VIDEO),1)
KERNEL_OPTIONS += -DSTREAM_MUSIC_RAM=1 -DSONG_BUFFER_SIZE=128 -DSTREAM_MUSIC_DEBUG=1
else
KERNEL_OPTIONS += -DSTREAM_MUSIC_RAM=1 -DSONG_BUFFER_SIZE=16
endif
else
KERNEL_OPTIONS += -DSTREAM_MUSIC_RAM=0
endif

# The game never formats EEPROM.
KERNEL_OPTIONS += -DNO_EEPROM_FORMAT=1
WITH_SUPER_MOUSE ?= 1

GAME_OPTIONS  = -DWITH_IMAGE_TEXTURES=0
GAME_OPTIONS += -DWITH_VECTOR_TEXTURES=1
GAME_OPTIONS += -DWITH_SPRITE_OUTLINES=1
GAME_OPTIONS += -DWITH_RENDER_OCCLUSION_EARLY_OUT=1
RENDER_CELL_WINDOW_W ?= 15
RENDER_CELL_WINDOW_H ?= 15
GAME_OPTIONS += -DRENDER_CELL_WINDOW_W=$(RENDER_CELL_WINDOW_W)
GAME_OPTIONS += -DRENDER_CELL_WINDOW_H=$(RENDER_CELL_WINDOW_H)
GAME_OPTIONS += -DMAX_QUEUED_DRAWABLES=8
GAME_OPTIONS += -DENEMY_MANAGER_MAX_ENEMIES=19
GAME_OPTIONS += -DPARTICLE_SYSTEM_MANAGER_MAX_SYSTEMS=4
GAME_OPTIONS += -DPROJECTILE_MANAGER_MAX_PROJECTILES=4
SERIAL_INPUT_RING_SIZE ?= 8
GAME_OPTIONS += -DSERIAL_INPUT_RING_SIZE=$(SERIAL_INPUT_RING_SIZE)
SERIAL_INPUT_DELAY_FRAMES ?= 1
GAME_OPTIONS += -DSERIAL_INPUT_DELAY_FRAMES=$(SERIAL_INPUT_DELAY_FRAMES)
SERIAL_HANDSHAKE_TIMEOUT_FRAMES ?= 240
GAME_OPTIONS += -DSERIAL_HANDSHAKE_TIMEOUT_FRAMES=$(SERIAL_HANDSHAKE_TIMEOUT_FRAMES)
GAME_OPTIONS += -DWITH_CAMERA_TILT_BOB=1
GAME_OPTIONS += -DEX_COMPACT_PROJECTION_LUT=$(EX_COMPACT_PROJECTION_LUT)
GAME_OPTIONS += -DTARGET_VSYNC_FRAMES=2
FAST_PROJECTION_LUT ?= 1
GAME_OPTIONS += -DWITH_FAST_PROJECTION_LUT=$(FAST_PROJECTION_LUT)
WITH_ATTRACT_DEMOS ?= 1
GAME_OPTIONS += -DWITH_ATTRACT_DEMOS=$(WITH_ATTRACT_DEMOS)
ATTRACT_IDLE_FRAMES ?= 900
GAME_OPTIONS += -DATTRACT_IDLE_FRAMES=$(ATTRACT_IDLE_FRAMES)
WITH_MINIMAP ?= 1
GAME_OPTIONS += -DWITH_MINIMAP=$(WITH_MINIMAP)
SPISTORE_DETECT_MAX_PAGES ?= 16
GAME_OPTIONS += -DSPISTORE_DETECT_MAX_PAGES=$(SPISTORE_DETECT_MAX_PAGES)
GAME_OPTIONS += -DWITH_UZENET=$(WITH_UZENET)
GAME_OPTIONS += -DEXTERNAL_MUSIC=$(EXTERNAL_MUSIC)
GAME_OPTIONS += -DWITH_SPI_PVS=$(WITH_SPI_PVS)
UZENET_INPUT_DELAY_FRAMES ?= 4
GAME_OPTIONS += -DUZENET_INPUT_DELAY_FRAMES=$(UZENET_INPUT_DELAY_FRAMES)
GAME_OPTIONS += -DWITH_SUPER_MOUSE=$(WITH_SUPER_MOUSE)
SUPER_MOUSE_MAX_TURN ?= 32
GAME_OPTIONS += -DSUPER_MOUSE_MAX_TURN=$(SUPER_MOUSE_MAX_TURN)

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -Wno-unused-parameter -gdwarf-2 -std=gnu99
CFLAGS += -DF_CPU=28636360UL -Os -fsigned-char
CFLAGS += -ffunction-sections -fdata-sections -fno-toplevel-reorder
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)

## Game-only compile options. Keep these off the kernel files.
GAME_CFLAGS = $(CFLAGS)
GAME_CFLAGS += -fshort-enums
GAME_CFLAGS += $(GAME_OPTIONS)

## Assembly specific flags
ASMFLAGS = $(CFLAGS)
ASMFLAGS += -D__ASSEMBLER__
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(PROJECT).map
LDFLAGS += -Wl,-gc-sections
# Let the AVR linker shorten absolute CALL/JMP instructions to relative forms
# once final section placement is known. This reduces flash without changing C
# code or adding runtime overhead.
LDFLAGS += -Wl,--relax

## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

## Kernel objects
KERNEL_OBJECTS = \
	uzeboxVideoEngineCore.o \
	uzeboxCore.o \
	uzeboxSoundEngine.o \
	uzeboxSoundEngineCore.o \
	uzeboxVideoEngine.o

## Game objects
GAME_OBJECTS = \
	Draw.o \
	SpriteOutlineAvr.o \
	Enemy.o \
	Entity.o \
	Font.o \
	Demo.o \
	Game.o \
	Map.o \
	MapGenerator.o \
	Menu.o \
	NetworkWorkspace.o \
	Particle.o \
	Player.o \
	Projectile.o \
	SerialLink.o \
	Sounds.o \
	SuperMouse.o \
	Screen.o \
	ScreenAvr.o

ifeq ($(WITH_UZENET),1)
GAME_OBJECTS += UzeNet.o un_minimal_avr.o JoinState.o
endif

ifeq ($(WITH_SPI_PVS),1)
GAME_OBJECTS += Pvs.o
endif

# EX music and PVS use SPI RAM. UzeNet's UART-v4 state fits entirely in the
# shared UzeLink workspace; it no longer stores packet rings off-chip.
ifneq ($(filter 1,$(WITH_UZENET) $(EXTERNAL_MUSIC) $(WITH_SPI_PVS)),)
KERNEL_OBJECTS += spiram.o
GAME_OBJECTS += SpiStore.o
endif

ifeq ($(EXTERNAL_MUSIC),1)
KERNEL_OBJECTS += pff.o diskio.o
# External music uses Petit FatFs directly so SDHC/FAT32 support does not
# depend on bootloader-version dispatch in bootlib.
KERNEL_OPTIONS += -DPF_USE_LSEEK=1 -DPF_USE_WRITE=0
endif

## Objects that must be built in order to link
OBJECTS = $(KERNEL_OBJECTS) $(GAME_OBJECTS)
ifeq ($(WITH_SPI_VIDEO),1)
GAME_OBJECTS += SpiVideo.o
endif

## Objects explicitly added by the user
LINKONLYOBJECTS =

## Include Directories
INCLUDES = -I"." -I"$(KERNEL_DIR)" -I"$(KERNEL_DIR)/videoMode23" -I"$(KERNEL_DIR)/petitfatfs" -I".." -I"../Generated"
ifeq ($(WITH_UZENET),1)
INCLUDES += -I"$(UZENET_FIRMWARE)/client" -I"$(UZENET_FIRMWARE)/include"
endif

## Resources
PYTHON = python3 -S
SOUND_PATCHES = ../Generated/SoundPatches.inc
MUSIC_PATCHES = ../Generated/MusicPatches.inc
RESOURCES = $(SOUND_PATCHES) $(MUSIC_PATCHES)
RESOURCES += ../Generated/music-uncompressed/game_mus.inc ../Generated/music-compressed.inc
MUSIC_METADATA = ../Generated/MusicData.inc
DATA_CONFIG = ../Generated/catacombs-data.cfg
DATA_FILE = CATACMBS.DAT

ifeq ($(EXTERNAL_MUSIC),1)
EXTERNAL_RESOURCES = $(MUSIC_METADATA) $(DATA_FILE)
else
EXTERNAL_RESOURCES =
endif

## Build
all: $(RESOURCES) $(EXTERNAL_RESOURCES) $(TARGET) $(PROJECT).hex $(PROJECT).lss $(ROMNAME).UZE size

## Generated resources
$(SOUND_PATCHES): ../Tools/ArduboySounds.c ../Tools/arduboy_tones_to_uzebox_patches.py
	@mkdir -p ../Generated
	$(PYTHON) ../Tools/arduboy_tones_to_uzebox_patches.py $< $@

../Generated/music-uncompressed/game_mus.inc: ../Generated/game.mid
	@mkdir -p ../Generated/music-uncompressed
	$(UZEBIN_DIR)/midiconv -f16 ../Generated/game.mid ../Generated/music-uncompressed/game_mus.inc -vgame_mus

MIDI_UNCOMPRESSED_LIST = ../Generated/music-uncompressed/game_mus.inc

##Rebuild compressed music resources
../Generated/music-compressed.inc: $(MIDI_UNCOMPRESSED_LIST)
	$(UZEBIN_DIR)/mconvert ../Generated/music-compression.cfg

$(MUSIC_METADATA): ../Generated/music-compressed.inc ../Tools/music_inc_metadata.py
	$(PYTHON) ../Tools/music_inc_metadata.py $< $@

$(DATA_FILE): ../Generated/music-compressed.inc ../Tools/bundle_music.py
	$(PYTHON) ../Tools/bundle_music.py --data $< $@

## Compile Kernel files
ifeq ($(WITH_SPI_VIDEO),1)
spi_video_generated.s: ../Tools/build_spi_video.py $(KERNEL_DIR)/videoMode23/videoMode23.s
	$(PYTHON) ../Tools/build_spi_video.py $(KERNEL_DIR)/videoMode23/videoMode23.s $@
uzeboxVideoEngineCore.o: ../KernelPatch/spi_video_core.s spi_video_generated.s $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
else
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s $(KERNEL_DIR)/videoMode23/videoMode23.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
endif

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

pff.o: $(KERNEL_DIR)/petitfatfs/pff.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

## Keep cold/control code compact. Shared AVR prologues reduce repeated
## register-save/restore sequences. Hot sprite byte loops have dedicated AVR
## assembly; share the surrounding C prologues to keep EX within 60 KiB.
## Pvs retains its inline register saves. Benchmark Draw after changes.
UzeNet.o: GAME_CFLAGS += -fno-inline
UzeNet.o SerialLink.o Menu.o Demo.o Font.o JoinState.o Draw.o: GAME_CFLAGS += -mcall-prologues
ifeq ($(BUILD_EX),1)
Game.o Player.o: GAME_CFLAGS += -mcall-prologues
endif
# Share prologues in the level generator, which only runs between floors.
MapGenerator.o: GAME_CFLAGS += -mcall-prologues
# SD loading only runs at startup; share its register-save code too.
pff.o: CFLAGS += -mcall-prologues

## Compile game sources from ../ into this ./default build directory
%.o: ../%.c
	$(CC) $(INCLUDES) $(GAME_CFLAGS) -c $< -o $@

ScreenAvr.o: ../ScreenAvr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

SpriteOutlineAvr.o: ../SpriteOutlineAvr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

un_minimal_avr.o: $(UZENET_FIRMWARE)/client/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

# Rebuild after option changes, including direct BUILD_EX=0/1 all switches.
.PHONY: FORCE
FORCE:
.build-options: FORCE
	@printf '%s\n' '$(BUILD_EX) $(KERNEL_OPTIONS) $(GAME_OPTIONS) $(UZENET_FIRMWARE)' > $@.tmp
	@cmp -s $@.tmp $@ || cp $@.tmp $@
	@rm -f $@.tmp
$(OBJECTS): Makefile .build-options

ifeq ($(WITH_UZENET),1)
UzeNet.o: ../Generated/UzeNetCompat.h
../Generated/UzeNetCompat.h: FORCE ../Tools/net_compat.py $(RESOURCES) $(EXTERNAL_RESOURCES)
	$(PYTHON) ../Tools/net_compat.py --firmware "$(UZENET_FIRMWARE)" --options='$(GAME_OPTIONS)'
endif

## Explicit generated-header dependencies
Sounds.o: $(SOUND_PATCHES) $(MUSIC_PATCHES) ../Generated/music-uncompressed/game_mus.inc ../Generated/music-compressed.inc $(if $(filter 1,$(EXTERNAL_MUSIC)),$(MUSIC_METADATA))
Draw.o: ../SpriteOutline.inc ../Generated/ProjectionScaleLUT.inc ../Generated/ProjectionScaleLUTEx.inc

## Link
$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	$(OBJCOPY) -O ihex $(HEX_FLASH_FLAGS) $< $@

%.lss: $(TARGET)
	$(OBJDUMP) -h -S $< > $@

%.UZE: $(PROJECT).hex $(INFO) $(EXTERNAL_RESOURCES) ../Tools/bundle_music.py
	$(UZEBIN_DIR)/packrom $(PROJECT).hex $@ $(INFO)

size: ${TARGET}
	@echo
	@$(SIZE) -C --mcu=${MCU} ${TARGET}

## Self-contained build: music in flash, UzeNet omitted.
.PHONY: standard
standard:
	$(MAKE) clean-build
	$(MAKE) BUILD_EX=0 all

## Extended build: SPI RAM + UzeNet + CATACMBS.DAT streamed music.
.PHONY: ex
ex:
	$(MAKE) clean-build
	$(MAKE) BUILD_EX=1 all

# Discoverable alias for the online-capable EX ROM; standard keeps cable play.
.PHONY: uzenet
uzenet: ex


## Normal build: produce both final Uzebox variants in default/.
.PHONY: variants
variants:
	-rm -f CATACMBS.UZE CATACMEX.UZE CATACMBS.DAT
	$(MAKE) standard
	$(MAKE) ex
	@echo
	@echo "Built CATACMBS.UZE, CATACMEX.UZE, and CATACMBS.DAT"

## Remove intermediates without deleting distributable UZE files.
.PHONY: clean-build
clean-build:
	-rm -rf *.o $(PROJECT).* dep/* \
		$(MUSIC_METADATA) $(MIDI_UNCOMPRESSED_LIST) ../Generated/music-compressed.inc

## Clean target
.PHONY: all clean clean-build size standard ex variants
clean: clean-build
	-rm -f *.uze *.UZE $(DATA_FILE)

## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
