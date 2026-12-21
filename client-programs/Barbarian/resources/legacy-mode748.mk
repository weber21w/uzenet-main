###############################################################################
# Makefile for the project Barbarian
###############################################################################

## General Flags
PROJECT = Barbarian
GAME = Barbarian
UZE_SHORT = BARBARIA
UZE_FILE = $(UZE_SHORT).uze
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO=../gameinfo.properties
UZEBIN_DIR = ../../../bin

## Kernel settings
KERNEL_DIR = ../../../kernel

## Escape spaces in mixer path (due to custom sounds.inc)
EMPTY:=
SPACE:= $(EMPTY) $(EMPTY)
SPACE_ESC:= \$(SPACE)
MIX_PATH:= $(realpath ../data/sounds.inc)
MIX_PATH_ESC:= $(subst $(SPACE),$(SPACE_ESC),$(MIX_PATH))

KERNEL_OPTIONS  = -DVIDEO_MODE=748 -DINTRO_LOGO=0 -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0 -DAUDIO_OUT_HSYNC_CYCLES=230
BARB_NET ?= 1
UZENET_DIR ?= /mnt/c/uzenet-master/custom-firmware
ifeq ($(BARB_NET),1)
KERNEL_OPTIONS += -DBARB_NET=1
NET_OBJECTS = un_minimal_avr.o un_uart_avr.o
NET_CORE = net-kernel/uzeboxSoundEngineCore.s
else
NET_CORE = net-kernel/uzeboxSoundEngineCore.s
endif

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fdata-sections -fno-inline-functions-called-once -fno-toplevel-reorder -mcall-prologues -mrelax
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)
CFLAGS += -DBARB_USE_UZEBOX_SOUND=1 -DBARB_ENABLE_SPRITE_FLASH_DATA=0 -DBARB_M748_TEST_PATTERN=$(BARB_M748_TEST_PATTERN) -DBARB_M748_FULL_DEMO_TEST=$(BARB_M748_FULL_DEMO_TEST) -DBARB_M748_FULL_ROW_TABLE=$(BARB_M748_FULL_ROW_TABLE)
CFLAGS += -DBARB_M748_RENDER_START=$(BARB_M748_RENDER_START) -DBARB_M748_RENDER_LINES=$(BARB_M748_RENDER_LINES) -DBARB_BG_CROP_TOP=$(BARB_BG_CROP_TOP) -DBARB_DEBUG_BG_CYCLE=$(BARB_DEBUG_BG_CYCLE) -DBARB_DEBUG_BG_AUTO_FRAMES=$(BARB_DEBUG_BG_AUTO_FRAMES) -DBARB_DEBUG_FRAME_VSYNC_COUNTER=$(BARB_DEBUG_FRAME_VSYNC_COUNTER) -DBARB_SPI_YIELD_ENABLE=$(BARB_SPI_YIELD_ENABLE) -DBARB_RESTORE_SKIP_REDRAW_SPANS=$(BARB_RESTORE_SKIP_REDRAW_SPANS) -DBARB_DEBUG_WALK_SPRITE=$(BARB_DEBUG_WALK_SPRITE) -DBARB_DEBUG_SKIP_GAMEPLAY=$(BARB_DEBUG_SKIP_GAMEPLAY) -DBARB_DEBUG_FLASH_SPRITE_SOURCE=$(BARB_DEBUG_FLASH_SPRITE_SOURCE) -DBARB_DEBUG_RENDER_INTERVAL=$(BARB_DEBUG_RENDER_INTERVAL) -DBARB_DEBUG_SPI_STATS=$(BARB_DEBUG_SPI_STATS) -DBARB_RENDER_FIRST=$(BARB_RENDER_FIRST) -DBARB_DEBUG_AUDIO_SERVICE=$(BARB_DEBUG_AUDIO_SERVICE) -DBARB_AUDIO_STAGE_SLOT_BYTES=$(BARB_AUDIO_STAGE_SLOT_BYTES) -DBARB_AUDIO_STAGE_CHUNKS_PER_FRAME=$(BARB_AUDIO_STAGE_CHUNKS_PER_FRAME) -DBARB_AUDIO_STAGE_CHUNK_BYTES=$(BARB_AUDIO_STAGE_CHUNK_BYTES) -DBARB_PLAYER_B_COLOR_INDEX=$(BARB_PLAYER_B_COLOR_INDEX)
CFLAGS += -include m74cfg.h

## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections
LDFLAGS += -Wl,--relax

USE_LTO ?= 0
# avr-gcc 5.4 often grows this project with LTO; leave it opt-in only.
ifeq ($(USE_LTO),1)
CFLAGS += -flto
LDFLAGS += -flto
endif

## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

## Objects that must be built in order to link
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o spiram.o sdBase.o $(GAME).o $(NET_OBJECTS)

## Objects explicitly added by the user
LINKONLYOBJECTS =

## Include Directories
INCLUDES = -I"$(KERNEL_DIR)"
INCLUDES += -Inet-kernel -I$(UZENET_DIR)/client -I$(UZENET_DIR)/include

# Resource generation is dependency-based. It does not rebuild unless source assets,
# generated XML/CFG files, or converter inputs are newer than the outputs.
# Normal builds refresh generated media only when source assets changed. Use
# `make BUILD_MEDIA=0` to skip media dependency checks during code-only iteration.
BUILD_MEDIA ?= 1
BARB_M748_TEST_PATTERN ?= 0
BARB_M748_FULL_DEMO_TEST ?= 0
BARB_M748_FULL_ROW_TABLE ?= 0
BARB_M748_RENDER_START ?= 104
BARB_M748_RENDER_LINES ?= 112
BARB_BG_CROP_TOP ?= 8
BARB_DEBUG_BG_CYCLE ?= 0
BARB_DEBUG_BG_AUTO_FRAMES ?= 0
BARB_DEBUG_FRAME_VSYNC_COUNTER ?= 0
BARB_SPI_YIELD_ENABLE ?= 0
BARB_RESTORE_SKIP_REDRAW_SPANS ?= 1
BARB_DEBUG_WALK_SPRITE ?= 0
BARB_DEBUG_SKIP_GAMEPLAY ?= 0
BARB_DEBUG_FLASH_SPRITE_SOURCE ?= 0
BARB_DEBUG_RENDER_INTERVAL ?= 1
BARB_DEBUG_SPI_STATS ?= 0
BARB_RENDER_FIRST ?= 1
BARB_PLAYER_B_COLOR_INDEX ?= 3
BARB_DEBUG_AUDIO_SERVICE ?= 1
BARB_AUDIO_STAGE_SLOT_BYTES ?= 12288
BARB_AUDIO_STAGE_CHUNKS_PER_FRAME ?= 2
BARB_AUDIO_STAGE_CHUNK_BYTES ?= 64
ifeq ($(strip $(BARB_DEBUG_RENDER_INTERVAL)),)
BARB_DEBUG_RENDER_INTERVAL := 1
endif
ifeq ($(BUILD_MEDIA),1)
MEDIA_PREREQS = $(MEDIA_RESOURCES)
else
MEDIA_PREREQS =
endif

#Resources
GFX_RESOURCES += ../data/gfx-compressed/bg-arena.inc
GFX_RESOURCES += ../data/gfx-compressed/bg-forest.inc
GFX_RESOURCES += ../data/gfx-compressed/bg-menu.inc
GFX_RESOURCES += ../data/gfx-compressed/bg-plaine.inc
GFX_RESOURCES += ../data/gfx-compressed/bg-throne.inc
GFX_RESOURCES += ../data/gfx-compressed/bg-title.inc
GFX_RESOURCES += ../data/gfx-compressed/blood.inc
GFX_RESOURCES += ../data/gfx-compressed/crouch1.inc
GFX_RESOURCES += ../data/gfx-compressed/crouch2.inc
GFX_RESOURCES += ../data/gfx-compressed/death1.inc
GFX_RESOURCES += ../data/gfx-compressed/death2.inc
GFX_RESOURCES += ../data/gfx-compressed/death3.inc
GFX_RESOURCES += ../data/gfx-compressed/decap1.inc
GFX_RESOURCES += ../data/gfx-compressed/decap2.inc
GFX_RESOURCES += ../data/gfx-compressed/decap3.inc
GFX_RESOURCES += ../data/gfx-compressed/decap4.inc
GFX_RESOURCES += ../data/gfx-compressed/drax1.inc
GFX_RESOURCES += ../data/gfx-compressed/drax2.inc
GFX_RESOURCES += ../data/gfx-compressed/fall1.inc
GFX_RESOURCES += ../data/gfx-compressed/fall2.inc
GFX_RESOURCES += ../data/gfx-compressed/fall3.inc
GFX_RESOURCES += ../data/gfx-compressed/front1.inc
GFX_RESOURCES += ../data/gfx-compressed/front2.inc
GFX_RESOURCES += ../data/gfx-compressed/front3.inc
GFX_RESOURCES += ../data/gfx-compressed/gnome1.inc
GFX_RESOURCES += ../data/gfx-compressed/gnome2.inc
GFX_RESOURCES += ../data/gfx-compressed/gnome3.inc
GFX_RESOURCES += ../data/gfx-compressed/gnome4.inc
GFX_RESOURCES += ../data/gfx-compressed/guard-hi.inc
GFX_RESOURCES += ../data/gfx-compressed/guard-mid.inc
GFX_RESOURCES += ../data/gfx-compressed/head1.inc
GFX_RESOURCES += ../data/gfx-compressed/head2.inc
GFX_RESOURCES += ../data/gfx-compressed/head3.inc
GFX_RESOURCES += ../data/gfx-compressed/head4.inc
GFX_RESOURCES += ../data/gfx-compressed/head5.inc
GFX_RESOURCES += ../data/gfx-compressed/head6.inc
GFX_RESOURCES += ../data/gfx-compressed/headbutt1.inc
GFX_RESOURCES += ../data/gfx-compressed/headbutt2.inc
GFX_RESOURCES += ../data/gfx-compressed/idle1.inc
GFX_RESOURCES += ../data/gfx-compressed/idle2.inc
GFX_RESOURCES += ../data/gfx-compressed/idle3.inc
GFX_RESOURCES += ../data/gfx-compressed/jump1.inc
GFX_RESOURCES += ../data/gfx-compressed/jump2.inc
GFX_RESOURCES += ../data/gfx-compressed/kick1.inc
GFX_RESOURCES += ../data/gfx-compressed/kick2.inc
GFX_RESOURCES += ../data/gfx-compressed/knee1.inc
GFX_RESOURCES += ../data/gfx-compressed/knee3.inc
GFX_RESOURCES += ../data/gfx-compressed/life1.inc
GFX_RESOURCES += ../data/gfx-compressed/life2.inc
GFX_RESOURCES += ../data/gfx-compressed/marianna1.inc
GFX_RESOURCES += ../data/gfx-compressed/marianna2.inc
GFX_RESOURCES += ../data/gfx-compressed/middle1.inc
GFX_RESOURCES += ../data/gfx-compressed/middle2.inc
GFX_RESOURCES += ../data/gfx-compressed/middle3.inc
GFX_RESOURCES += ../data/gfx-compressed/neck2.inc
GFX_RESOURCES += ../data/gfx-compressed/neck3.inc
GFX_RESOURCES += ../data/gfx-compressed/roll1.inc
GFX_RESOURCES += ../data/gfx-compressed/roll2.inc
GFX_RESOURCES += ../data/gfx-compressed/roll3.inc
GFX_RESOURCES += ../data/gfx-compressed/roll5.inc
GFX_RESOURCES += ../data/gfx-compressed/shadow-hd.inc
GFX_RESOURCES += ../data/gfx-compressed/shadow-j1.inc
GFX_RESOURCES += ../data/gfx-compressed/shadow-j2.inc
GFX_RESOURCES += ../data/gfx-compressed/spin1.inc
GFX_RESOURCES += ../data/gfx-compressed/spin2.inc
GFX_RESOURCES += ../data/gfx-compressed/spin3.inc
GFX_RESOURCES += ../data/gfx-compressed/stand.inc
GFX_RESOURCES += ../data/gfx-compressed/touche1.inc
GFX_RESOURCES += ../data/gfx-compressed/touche2.inc
GFX_RESOURCES += ../data/gfx-compressed/victory1.inc
GFX_RESOURCES += ../data/gfx-compressed/victory2.inc
GFX_RESOURCES += ../data/gfx-compressed/victory3.inc
GFX_RESOURCES += ../data/gfx-compressed/walk1.inc
GFX_RESOURCES += ../data/gfx-compressed/walk2.inc
GFX_RESOURCES += ../data/gfx-compressed/walk3.inc
GFX_RESOURCES += ../data/gfx-compressed/web_od1.inc
GFX_RESOURCES += ../data/gfx-compressed/web_od2.inc
GFX_RESOURCES += ../data/gfx-compressed/web_od3.inc
GFX_RESOURCES += ../data/gfx-compressed/web_od4.inc
GFX_PACKED_RESOURCES += ../data/BARB-GFX.DAT
GFX_PACKED_RESOURCES += ../data/bg-defs.inc
SPR_PACKED_RESOURCES += ../data/BARB-SPR.DAT
SPR_PACKED_RESOURCES += ../data/sprite-spanfmt.inc
SPR_PACKED_RESOURCES += ../data/debug-sprite-spanfmt.inc

SFX_UNCOMPRESSED_LIST += ../resources/sfx/bell.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/block1.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/block2.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/block3.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/deathfall.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/decapitated.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/fall.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/fire.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/footcut.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/guard.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/head1.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/head2.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/headhit.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/hit1.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/hit2.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/hit3.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/laugh.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/miss.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/neckswing.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/pain1.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/pain2.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/prepare.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/roll.raw
SFX_UNCOMPRESSED_LIST += ../resources/sfx/wait.raw
SFX_PACKED_RESOURCES += ../data/BARB-SND.DAT

MUSIC_UNCOMPRESSED_RESOURCES += ../data/music-uncompressed/track1.inc
MUSIC_UNCOMPRESSED_RESOURCES += ../data/music-uncompressed/track2.inc
MUSIC_UNCOMPRESSED_RESOURCES += ../data/music-uncompressed/track3.inc
MUSIC_RESOURCES += $(MUSIC_UNCOMPRESSED_RESOURCES)
MUSIC_RESOURCES += ../data/music-compressed.inc

MEDIA_RESOURCES = $(GFX_RESOURCES) $(GFX_PACKED_RESOURCES) $(SPR_PACKED_RESOURCES) $(MUSIC_RESOURCES) $(SFX_PACKED_RESOURCES) BARBDATA.DAT
GENERATED_MEDIA = $(MEDIA_RESOURCES)

## Build
all: $(MEDIA_PREREQS) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(UZE_FILE) size

.PHONY: media
media: $(MEDIA_RESOURCES)

## Rebuild resources
../data/gfx-compressed/bg-arena.inc: ../resources/gfx/bg-arena.png ../resources/palette/arena-palette.png ../data/generated-xml/bg-arena.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/bg-arena.xml

../data/gfx-compressed/bg-forest.inc: ../resources/gfx/bg-forest.png ../resources/palette/forest-palette.png ../data/generated-xml/bg-forest.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/bg-forest.xml

../data/gfx-compressed/bg-menu.inc: ../resources/gfx/bg-menu.png ../resources/palette/player-palette.png ../data/generated-xml/bg-menu.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/bg-menu.xml

../data/gfx-compressed/bg-plaine.inc: ../resources/gfx/bg-plaine.png ../resources/palette/plaine-palette.png ../data/generated-xml/bg-plaine.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/bg-plaine.xml

../data/gfx-compressed/bg-throne.inc: ../resources/gfx/bg-throne.png ../resources/palette/throne-palette.png ../data/generated-xml/bg-throne.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/bg-throne.xml

../data/gfx-compressed/bg-title.inc: ../resources/gfx/bg-title.png ../resources/palette/title-palette.png ../data/generated-xml/bg-title.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/bg-title.xml

../data/gfx-compressed/blood.inc: ../resources/gfx/blood.png ../resources/palette/player-palette.png ../data/generated-xml/blood.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/blood.xml

../data/gfx-compressed/crouch1.inc: ../resources/gfx/crouch1.png ../resources/palette/player-palette.png ../data/generated-xml/crouch1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/crouch1.xml

../data/gfx-compressed/crouch2.inc: ../resources/gfx/crouch2.png ../resources/palette/player-palette.png ../data/generated-xml/crouch2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/crouch2.xml

../data/gfx-compressed/death1.inc: ../resources/gfx/death1.png ../resources/palette/player-palette.png ../data/generated-xml/death1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/death1.xml

../data/gfx-compressed/death2.inc: ../resources/gfx/death2.png ../resources/palette/player-palette.png ../data/generated-xml/death2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/death2.xml

../data/gfx-compressed/death3.inc: ../resources/gfx/death3.png ../resources/palette/player-palette.png ../data/generated-xml/death3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/death3.xml

../data/gfx-compressed/decap1.inc: ../resources/gfx/decap1.png ../resources/palette/player-palette.png ../data/generated-xml/decap1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/decap1.xml

../data/gfx-compressed/decap2.inc: ../resources/gfx/decap2.png ../resources/palette/player-palette.png ../data/generated-xml/decap2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/decap2.xml

../data/gfx-compressed/decap3.inc: ../resources/gfx/decap3.png ../resources/palette/player-palette.png ../data/generated-xml/decap3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/decap3.xml

../data/gfx-compressed/decap4.inc: ../resources/gfx/decap4.png ../resources/palette/player-palette.png ../data/generated-xml/decap4.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/decap4.xml

../data/gfx-compressed/drax1.inc: ../resources/gfx/drax1.png ../resources/palette/drax-palette.png ../data/generated-xml/drax1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/drax1.xml

../data/gfx-compressed/drax2.inc: ../resources/gfx/drax2.png ../resources/palette/drax-palette.png ../data/generated-xml/drax2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/drax2.xml

../data/gfx-compressed/fall1.inc: ../resources/gfx/fall1.png ../resources/palette/player-palette.png ../data/generated-xml/fall1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/fall1.xml

../data/gfx-compressed/fall2.inc: ../resources/gfx/fall2.png ../resources/palette/player-palette.png ../data/generated-xml/fall2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/fall2.xml

../data/gfx-compressed/fall3.inc: ../resources/gfx/fall3.png ../resources/palette/player-palette.png ../data/generated-xml/fall3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/fall3.xml

../data/gfx-compressed/front1.inc: ../resources/gfx/front1.png ../resources/palette/player-palette.png ../data/generated-xml/front1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/front1.xml

../data/gfx-compressed/front2.inc: ../resources/gfx/front2.png ../resources/palette/player-palette.png ../data/generated-xml/front2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/front2.xml

../data/gfx-compressed/front3.inc: ../resources/gfx/front3.png ../resources/palette/player-palette.png ../data/generated-xml/front3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/front3.xml

../data/gfx-compressed/gnome1.inc: ../resources/gfx/gnome1.png ../resources/palette/player-palette.png ../data/generated-xml/gnome1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/gnome1.xml

../data/gfx-compressed/gnome2.inc: ../resources/gfx/gnome2.png ../resources/palette/player-palette.png ../data/generated-xml/gnome2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/gnome2.xml

../data/gfx-compressed/gnome3.inc: ../resources/gfx/gnome3.png ../resources/palette/player-palette.png ../data/generated-xml/gnome3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/gnome3.xml

../data/gfx-compressed/gnome4.inc: ../resources/gfx/gnome4.png ../resources/palette/player-palette.png ../data/generated-xml/gnome4.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/gnome4.xml

../data/gfx-compressed/guard-hi.inc: ../resources/gfx/guard-hi.png ../resources/palette/player-palette.png ../data/generated-xml/guard-hi.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/guard-hi.xml

../data/gfx-compressed/guard-mid.inc: ../resources/gfx/guard-mid.png ../resources/palette/player-palette.png ../data/generated-xml/guard-mid.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/guard-mid.xml

../data/gfx-compressed/head1.inc: ../resources/gfx/head1.png ../resources/palette/player-palette.png ../data/generated-xml/head1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/head1.xml

../data/gfx-compressed/head2.inc: ../resources/gfx/head2.png ../resources/palette/player-palette.png ../data/generated-xml/head2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/head2.xml

../data/gfx-compressed/head3.inc: ../resources/gfx/head3.png ../resources/palette/player-palette.png ../data/generated-xml/head3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/head3.xml

../data/gfx-compressed/head4.inc: ../resources/gfx/head4.png ../resources/palette/player-palette.png ../data/generated-xml/head4.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/head4.xml

../data/gfx-compressed/head5.inc: ../resources/gfx/head5.png ../resources/palette/player-palette.png ../data/generated-xml/head5.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/head5.xml

../data/gfx-compressed/head6.inc: ../resources/gfx/head6.png ../resources/palette/player-palette.png ../data/generated-xml/head6.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/head6.xml

../data/gfx-compressed/headbutt1.inc: ../resources/gfx/headbutt1.png ../resources/palette/player-palette.png ../data/generated-xml/headbutt1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/headbutt1.xml

../data/gfx-compressed/headbutt2.inc: ../resources/gfx/headbutt2.png ../resources/palette/player-palette.png ../data/generated-xml/headbutt2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/headbutt2.xml

../data/gfx-compressed/idle1.inc: ../resources/gfx/idle1.png ../resources/palette/player-palette.png ../data/generated-xml/idle1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/idle1.xml

../data/gfx-compressed/idle2.inc: ../resources/gfx/idle2.png ../resources/palette/player-palette.png ../data/generated-xml/idle2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/idle2.xml

../data/gfx-compressed/idle3.inc: ../resources/gfx/idle3.png ../resources/palette/player-palette.png ../data/generated-xml/idle3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/idle3.xml

../data/gfx-compressed/jump1.inc: ../resources/gfx/jump1.png ../resources/palette/player-palette.png ../data/generated-xml/jump1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/jump1.xml

../data/gfx-compressed/jump2.inc: ../resources/gfx/jump2.png ../resources/palette/player-palette.png ../data/generated-xml/jump2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/jump2.xml

../data/gfx-compressed/kick1.inc: ../resources/gfx/kick1.png ../resources/palette/player-palette.png ../data/generated-xml/kick1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/kick1.xml

../data/gfx-compressed/kick2.inc: ../resources/gfx/kick2.png ../resources/palette/player-palette.png ../data/generated-xml/kick2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/kick2.xml

../data/gfx-compressed/knee1.inc: ../resources/gfx/knee1.png ../resources/palette/player-palette.png ../data/generated-xml/knee1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/knee1.xml

../data/gfx-compressed/knee3.inc: ../resources/gfx/knee3.png ../resources/palette/player-palette.png ../data/generated-xml/knee3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/knee3.xml

../data/gfx-compressed/life1.inc: ../resources/gfx/life1.png ../resources/palette/player-palette.png ../data/generated-xml/life1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/life1.xml

../data/gfx-compressed/life2.inc: ../resources/gfx/life2.png ../resources/palette/player-palette.png ../data/generated-xml/life2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/life2.xml

../data/gfx-compressed/marianna1.inc: ../resources/gfx/marianna1.png ../resources/palette/player-palette.png ../data/generated-xml/marianna1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/marianna1.xml

../data/gfx-compressed/marianna2.inc: ../resources/gfx/marianna2.png ../resources/palette/player-palette.png ../data/generated-xml/marianna2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/marianna2.xml

../data/gfx-compressed/middle1.inc: ../resources/gfx/middle1.png ../resources/palette/player-palette.png ../data/generated-xml/middle1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/middle1.xml

../data/gfx-compressed/middle2.inc: ../resources/gfx/middle2.png ../resources/palette/player-palette.png ../data/generated-xml/middle2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/middle2.xml

../data/gfx-compressed/middle3.inc: ../resources/gfx/middle3.png ../resources/palette/player-palette.png ../data/generated-xml/middle3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/middle3.xml

../data/gfx-compressed/neck2.inc: ../resources/gfx/neck2.png ../resources/palette/player-palette.png ../data/generated-xml/neck2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/neck2.xml

../data/gfx-compressed/neck3.inc: ../resources/gfx/neck3.png ../resources/palette/player-palette.png ../data/generated-xml/neck3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/neck3.xml

../data/gfx-compressed/roll1.inc: ../resources/gfx/roll1.png ../resources/palette/player-palette.png ../data/generated-xml/roll1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/roll1.xml

../data/gfx-compressed/roll2.inc: ../resources/gfx/roll2.png ../resources/palette/player-palette.png ../data/generated-xml/roll2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/roll2.xml

../data/gfx-compressed/roll3.inc: ../resources/gfx/roll3.png ../resources/palette/player-palette.png ../data/generated-xml/roll3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/roll3.xml

../data/gfx-compressed/roll5.inc: ../resources/gfx/roll5.png ../resources/palette/player-palette.png ../data/generated-xml/roll5.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/roll5.xml

../data/gfx-compressed/shadow-hd.inc: ../resources/gfx/shadow-hd.png ../resources/palette/player-palette.png ../data/generated-xml/shadow-hd.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/shadow-hd.xml

../data/gfx-compressed/shadow-j1.inc: ../resources/gfx/shadow-j1.png ../resources/palette/player-palette.png ../data/generated-xml/shadow-j1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/shadow-j1.xml

../data/gfx-compressed/shadow-j2.inc: ../resources/gfx/shadow-j2.png ../resources/palette/player-palette.png ../data/generated-xml/shadow-j2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/shadow-j2.xml

../data/gfx-compressed/spin1.inc: ../resources/gfx/spin1.png ../resources/palette/player-palette.png ../data/generated-xml/spin1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/spin1.xml

../data/gfx-compressed/spin2.inc: ../resources/gfx/spin2.png ../resources/palette/player-palette.png ../data/generated-xml/spin2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/spin2.xml

../data/gfx-compressed/spin3.inc: ../resources/gfx/spin3.png ../resources/palette/player-palette.png ../data/generated-xml/spin3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/spin3.xml

../data/gfx-compressed/stand.inc: ../resources/gfx/stand.png ../resources/palette/player-palette.png ../data/generated-xml/stand.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/stand.xml

../data/gfx-compressed/touche1.inc: ../resources/gfx/touche1.png ../resources/palette/player-palette.png ../data/generated-xml/touche1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/touche1.xml

../data/gfx-compressed/touche2.inc: ../resources/gfx/touche2.png ../resources/palette/player-palette.png ../data/generated-xml/touche2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/touche2.xml

../data/gfx-compressed/victory1.inc: ../resources/gfx/victory1.png ../resources/palette/player-palette.png ../data/generated-xml/victory1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/victory1.xml

../data/gfx-compressed/victory2.inc: ../resources/gfx/victory2.png ../resources/palette/player-palette.png ../data/generated-xml/victory2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/victory2.xml

../data/gfx-compressed/victory3.inc: ../resources/gfx/victory3.png ../resources/palette/player-palette.png ../data/generated-xml/victory3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/victory3.xml

../data/gfx-compressed/walk1.inc: ../resources/gfx/walk1.png ../resources/palette/player-palette.png ../data/generated-xml/walk1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/walk1.xml

../data/gfx-compressed/walk2.inc: ../resources/gfx/walk2.png ../resources/palette/player-palette.png ../data/generated-xml/walk2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/walk2.xml

../data/gfx-compressed/walk3.inc: ../resources/gfx/walk3.png ../resources/palette/player-palette.png ../data/generated-xml/walk3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/walk3.xml

../data/gfx-compressed/web_od1.inc: ../resources/gfx/web_od1.png ../resources/palette/player-palette.png ../data/generated-xml/web_od1.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/web_od1.xml

../data/gfx-compressed/web_od2.inc: ../resources/gfx/web_od2.png ../resources/palette/player-palette.png ../data/generated-xml/web_od2.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/web_od2.xml

../data/gfx-compressed/web_od3.inc: ../resources/gfx/web_od3.png ../resources/palette/player-palette.png ../data/generated-xml/web_od3.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/web_od3.xml

../data/gfx-compressed/web_od4.inc: ../resources/gfx/web_od4.png ../resources/palette/player-palette.png ../data/generated-xml/web_od4.xml
	$(UZEBIN_DIR)/gconvert ../data/generated-xml/web_od4.xml

../data/BARB-GFX.DAT ../data/bg-defs.inc: ../resources/make-bg-dat.py ../resources/gfx/bg-arena.png ../resources/gfx/bg-forest.png ../resources/gfx/bg-menu.png ../resources/gfx/bg-plaine.png ../resources/gfx/bg-throne.png ../resources/gfx/bg-title.png ../resources/palette/arena-palette.png ../resources/palette/forest-palette.png ../resources/palette/plaine-palette.png ../resources/palette/throne-palette.png ../resources/palette/title-palette.png
	python3 ../resources/make-bg-dat.py

../data/BARB-SPR.DAT ../data/sprite-spanfmt.inc ../data/debug-sprite-spanfmt.inc ../data/debug-sprite-spanfmt-data.inc: ../resources/make-debug-sprites.py ../resources/gfx/blood.png ../resources/gfx/crouch1.png ../resources/gfx/crouch2.png ../resources/gfx/death1.png ../resources/gfx/death2.png ../resources/gfx/death3.png ../resources/gfx/decap1.png ../resources/gfx/decap2.png ../resources/gfx/decap3.png ../resources/gfx/decap4.png ../resources/gfx/drax1.png ../resources/gfx/drax2.png ../resources/gfx/fall1.png ../resources/gfx/fall2.png ../resources/gfx/fall3.png ../resources/gfx/front1.png ../resources/gfx/front2.png ../resources/gfx/front3.png ../resources/gfx/gnome1.png ../resources/gfx/gnome2.png ../resources/gfx/gnome3.png ../resources/gfx/gnome4.png ../resources/gfx/guard-hi.png ../resources/gfx/guard-mid.png ../resources/gfx/head1.png ../resources/gfx/head2.png ../resources/gfx/head3.png ../resources/gfx/head4.png ../resources/gfx/head5.png ../resources/gfx/head6.png ../resources/gfx/headbutt1.png ../resources/gfx/headbutt2.png ../resources/gfx/idle1.png ../resources/gfx/idle2.png ../resources/gfx/idle3.png ../resources/gfx/jump1.png ../resources/gfx/jump2.png ../resources/gfx/kick1.png ../resources/gfx/kick2.png ../resources/gfx/knee1.png ../resources/gfx/knee3.png ../resources/gfx/life1.png ../resources/gfx/life2.png ../resources/gfx/marianna1.png ../resources/gfx/marianna2.png ../resources/gfx/middle1.png ../resources/gfx/middle2.png ../resources/gfx/middle3.png ../resources/gfx/neck2.png ../resources/gfx/neck3.png ../resources/gfx/roll1.png ../resources/gfx/roll2.png ../resources/gfx/roll3.png ../resources/gfx/roll5.png ../resources/gfx/shadow-hd.png ../resources/gfx/shadow-j1.png ../resources/gfx/shadow-j2.png ../resources/gfx/spin1.png ../resources/gfx/spin2.png ../resources/gfx/spin3.png ../resources/gfx/stand.png ../resources/gfx/touche1.png ../resources/gfx/touche2.png ../resources/gfx/victory1.png ../resources/gfx/victory2.png ../resources/gfx/victory3.png ../resources/gfx/walk1.png ../resources/gfx/walk2.png ../resources/gfx/walk3.png ../resources/gfx/web_od1.png ../resources/gfx/web_od2.png ../resources/gfx/web_od3.png ../resources/gfx/web_od4.png
	python3 ../resources/make-debug-sprites.py

../data/music-uncompressed/track1.inc: ../resources/midi/track1.mid
	$(UZEBIN_DIR)/midiconv -f 60 ../resources/midi/track1.mid ../data/music-uncompressed/track1.inc -vtrack1

../data/music-uncompressed/track2.inc: ../resources/midi/track2.mid
	$(UZEBIN_DIR)/midiconv -f 60 ../resources/midi/track2.mid ../data/music-uncompressed/track2.inc -vtrack2

../data/music-uncompressed/track3.inc: ../resources/midi/track3.mid
	$(UZEBIN_DIR)/midiconv -f 60 ../resources/midi/track3.mid ../data/music-uncompressed/track3.inc -vtrack3

../data/music-compressed.inc: ../data/music-compression.cfg $(MUSIC_UNCOMPRESSED_RESOURCES)
	$(UZEBIN_DIR)/mconvert ../data/music-compression.cfg

../data/BARB-SND.DAT: ../data/sd-gen-sound.cfg $(SFX_UNCOMPRESSED_LIST) ../data/music-compressed.inc
	$(UZEBIN_DIR)/dconvert ../data/sd-gen-sound.cfg

## Compile Kernel files
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxSoundEngineCore.o: $(NET_CORE)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

.PHONY: force-network
net-kernel/network_compat.h: force-network
	python3 ../tools/prepare_network.py

$(OBJECTS): net-kernel/network_compat.h
net-kernel/uzeboxSoundEngineCore.s: net-kernel/network_compat.h
	@test -f $@

un_minimal_avr.o: $(UZENET_DIR)/client/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
un_uart_avr.o: $(UZENET_DIR)/client/un_uart_avr.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

# Changing build profile must invalidate every kernel object as well as game C.
.PHONY: force-profile
.build-profile: force-profile
	@echo '$(BARB_NET)' | cmp -s - $@ || echo '$(BARB_NET)' > $@
$(OBJECTS): .build-profile

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

sdBase.o: $(KERNEL_DIR)/sdBase.S $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

## Compile game sources
#asmFunctions.o: ../asmFunctions.s
#	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

$(GAME).o: ../$(GAME).c $(MEDIA_PREREQS)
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

BARBDATA.DAT: ../data/BARB-GFX.DAT ../data/BARB-SPR.DAT ../data/BARB-SND.DAT
	cat ../data/BARB-GFX.DAT ../data/BARB-SPR.DAT ../data/BARB-SND.DAT > $@

.DELETE_ON_ERROR:
$(UZE_FILE): $(GAME).hex $(TARGET) BARBDATA.DAT ../tools/check_rom_budget.py
	python3 ../tools/build_timelines.py --check
	python3 ../tools/check_rom_budget.py $(TARGET)
	$(UZEBIN_DIR)/packrom $(GAME).hex $@ $(INFO)
	cp $@ $(GAME).uze

.PHONY: check-logic timelines
.PHONY: check-network
check-network: $(TARGET)
	python3 ../tests/check_network.py
	python3 ../tests/check_uart_timing.py

timelines:
	python3 ../tools/build_timelines.py

check-logic:
	python3 ../tools/build_timelines.py --check
	python3 ../tests/check_movement.py
	python3 ../tests/check_movement.py --jump
	python3 ../tests/check_movement.py --crouch
	python3 ../tests/check_logic.py
	python3 ../tests/check_round_reset.py
	$(HOSTCC) -std=c99 -Wall -Wextra -Werror ../tests/check_clock.c -o /tmp/barbarian-check-clock
	/tmp/barbarian-check-clock

HOSTCC ?= gcc

UNAME := $(shell sh -c 'uname -s 2>/dev/null || echo not')
AVRSIZEFLAGS := -A ${TARGET}
ifneq (,$(findstring MINGW,$(UNAME)))
AVRSIZEFLAGS := -C --mcu=${MCU} ${TARGET}
endif

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}

## Clean target
.PHONY: clean clean-media
clean:
	-rm -rf $(OBJECTS) $(GAME).* dep/* *.uze BARBDATA.DAT

clean-media:
	-rm -rf $(GENERATED_MEDIA)

## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
