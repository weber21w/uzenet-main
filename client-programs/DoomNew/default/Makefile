# MegaDoom for Uzebox Mode 23.
# `make` builds the launcher and flash-level bundle as MEGADOOM.UZE.
# FPS_COUNTER=1 enables the FPS overlay; SFX=0 disables gameplay effects.
# The shared kernel is copied into obj/kernel_shadow before compilation.


PROJECT = Doom Wireframe Mode23

.DEFAULT_GOAL := all
CHAINLOAD ?= 0
CHAIN_LAUNCHER ?= 0
CHAIN_RECORD ?= 1
ADPCM_BUNDLE ?= 0
ADPCM4 ?= 0
UZENET ?= 0
UZENET_FIRMWARE ?= ../../../custom-firmware
GAME_SOURCE ?= ../DoomWireframe.c
ifeq ($(CHAINLOAD),1)
EPISODE1 ?= 0
EXTERNAL_MAP ?= 0
EXTERNAL_SUPPORT ?= $(if $(filter E1M1,$(MAP)),1,0)
endif

E3M8_WAD ?= ../iwads/DOOM.WAD
JAGUAR_WAD ?= ../iwads/doom_jaguar.wad
JAGUAR_MAP_LAYOUT ?= hybrid
MAP ?= E1M1
ifeq ($(MAP),E1M1)
MAP_ID = 1
MAP_HEADER = ../maps/doom_map_e1m1.h
SUPPORT_BASE_BIN = ../data/doom_e1m1_support.bin
SUPPORT_UZE = DWE1M1.UZE
else ifeq ($(MAP),E1M2)
MAP_ID = 5
MAP_HEADER = ../maps/doom_map_e1m2.h
SUPPORT_BASE_BIN = ../data/doom_e1m2_support.bin
SUPPORT_UZE = DWE1M2.UZE
else ifeq ($(MAP),E1M3)
MAP_ID = 2
MAP_HEADER = ../maps/doom_map_e1m3.h
SUPPORT_BASE_BIN = ../data/doom_e1m3_support.bin
SUPPORT_UZE = DWE1M3.UZE
else ifeq ($(MAP),E1M4)
MAP_ID = 8
MAP_HEADER = ../maps/doom_map_e1m4.h
SUPPORT_BASE_BIN = ../data/doom_e1m4_support.bin
SUPPORT_UZE = DWE1M4.UZE
else ifeq ($(MAP),E1M5)
MAP_ID = 9
MAP_HEADER = ../maps/doom_map_e1m5.h
SUPPORT_BASE_BIN = ../data/doom_e1m5_support.bin
SUPPORT_UZE = DWE1M5.UZE
else ifeq ($(MAP),E1M6)
MAP_ID = 10
MAP_HEADER = ../maps/doom_map_e1m6.h
SUPPORT_BASE_BIN = ../data/doom_e1m6_support.bin
SUPPORT_UZE = DWE1M6.UZE
else ifeq ($(MAP),E1M7)
MAP_ID = 12
MAP_HEADER = ../maps/doom_map_e1m7.h
SUPPORT_BASE_BIN = ../data/doom_e1m7_support.bin
SUPPORT_UZE = DWE1M7.UZE
else ifeq ($(MAP),E1M8)
MAP_ID = 11
MAP_HEADER = ../maps/doom_map_e1m8.h
SUPPORT_BASE_BIN = ../data/doom_e1m8_support.bin
SUPPORT_UZE = DWE1M8.UZE
else ifeq ($(MAP),E3M8)
MAP_ID = 6
MAP_HEADER = ../maps/doom_map_e3m8.h
else ifeq ($(MAP),MAP01)
MAP_ID = 3
MAP_HEADER = ../maps/doom_map_map01.h
else ifeq ($(MAP),MAP02)
MAP_ID = 14
MAP_HEADER = ../maps/doom_map_map02.h
SUPPORT_BASE_BIN = ../data/doom_map02_support.bin
else ifeq ($(MAP),MAP07)
MAP_ID = 4
MAP_HEADER = ../maps/doom_map_map07.h
SUPPORT_BASE_BIN = ../data/doom_map07_support.bin
else ifeq ($(MAP),MAP32)
MAP_ID = 7
MAP_HEADER = ../maps/doom_map_map32.h
else ifeq ($(MAP),MAP08)
MAP_ID = 13
MAP_HEADER = ../maps/doom_map_map08.h
SUPPORT_BASE_BIN = ../data/doom_map08_support.bin
else ifeq ($(MAP),GDM01)
MAP_ID = 15
MAP_HEADER = ../maps/doom_map_gdm01.h
SUPPORT_BASE_BIN = ../data/doom_gdm01_support.bin
else ifeq ($(MAP),GDM03)
MAP_ID = 16
MAP_HEADER = ../maps/doom_map_gdm03.h
SUPPORT_BASE_BIN = ../data/doom_gdm03_support.bin
else ifeq ($(MAP),DW501)
MAP_ID = 17
MAP_HEADER = ../maps/doom_map_dw501.h
SUPPORT_BASE_BIN = ../data/doom_dw501_support.bin
else ifeq ($(MAP),DW502)
MAP_ID = 18
MAP_HEADER = ../maps/doom_map_dw502.h
SUPPORT_BASE_BIN = ../data/doom_dw502_support.bin
else
$(error Unknown MAP='$(MAP)'; use E1M1-E1M8, E3M8, MAP01, MAP02, MAP07, MAP08, MAP32, GDM01, GDM03, DW501, or DW502)
endif

GAME = DoomWireframe_$(MAP)
GAMEOBJ = DoomWireframe_$(MAP).o
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
UZEBOX_ROOT ?= $(if $(wildcard ../../../kernel/uzebox.h),../../..,../../../../uzebox-master)
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin/

BSP_PVS_PRUNE ?= 0
BSP_PVS_PRUNE_VALUE := $(if $(filter 1,$(strip $(BSP_PVS_PRUNE))),1,0)
ifeq ($(BSP_PVS_PRUNE_VALUE),1)
ifneq ($(MAP),E1M1)
$(error BSP_PVS_PRUNE=1 is currently validated only for MAP=E1M1)
endif
ifeq ($(strip $(SUPPORT_BASE_BIN)),)
$(error BSP_PVS_PRUNE=1 requires a bundled Jaguar Episode 1 map with external support)
endif
SUPPORT_ACCEL_BIN = obj/generated/doom_support_pvs.bin
BSP_PVS_HEADER = obj/generated/doom_bsp_pvs.h
else
SUPPORT_ACCEL_BIN = $(SUPPORT_BASE_BIN)
BSP_PVS_HEADER =
endif

EXTERNAL_MAP ?= $(if $(filter E1M1,$(MAP)),1,0)
EXTERNAL_MAP_VALUE := $(if $(filter 1,$(strip $(EXTERNAL_MAP))),1,0)
ifeq ($(EXTERNAL_MAP_VALUE),1)
ifneq ($(MAP),E1M1)
$(error EXTERNAL_MAP=1 is currently validated only for MAP=E1M1)
endif
SUPPORT_BIN = obj/generated/doom_level_external.bin
EXTERNAL_MAP_HEADER = obj/generated/doom_map_external.h
FLASH_BSP_HOT ?= 0
FAST_HOTPATH ?= 0
FAST_SEG_HOTPATH ?= 0
else
SUPPORT_BIN = $(SUPPORT_ACCEL_BIN)
EXTERNAL_MAP_HEADER =
FLASH_BSP_HOT ?= 0
endif
FLASH_BSP_HOT_VALUE := $(if $(filter 1,$(strip $(FLASH_BSP_HOT))),1,0)
ifeq ($(FLASH_BSP_HOT_VALUE),1)
ifneq ($(MAP),E1M1)
$(error FLASH_BSP_HOT=1 is currently generated only for MAP=E1M1)
endif
FLASH_BSP_HOT_HEADER = obj/generated/doom_flash_bsp_hot.h
else
FLASH_BSP_HOT_HEADER =
endif

EPISODE1 ?= 1
ifeq ($(EPISODE1),1)
GAME = DoomWireframe
GAMEOBJ = DoomWireframe.o
TARGET = $(GAME).elf
EXTERNAL_MAP = 1
EXTERNAL_MAP_VALUE = 1
MAP_HEADER = obj/generated/doom_episode_map.h
EXTERNAL_MAP_HEADER = obj/generated/doom_episode_map.h
SUPPORT_BIN = obj/generated/doom_catalog.bin
SUPPORT_UZE = DOOM.UZE
FLASH_BSP_HOT = 0
FLASH_BSP_HOT_VALUE = 0
FLASH_BSP_HOT_HEADER =
FAST_HOTPATH = 0
FAST_SEG_HOTPATH = 0
endif

ifeq ($(EXTERNAL_MAP_VALUE)$(BSP_PVS_PRUNE_VALUE),11)
RAM_RENDER_ORDER ?= 1
else
RAM_RENDER_ORDER ?= 0
endif
RAM_RENDER_ORDER_VALUE := $(if $(filter 1,$(strip $(RAM_RENDER_ORDER))),1,0)
ifeq ($(RAM_RENDER_ORDER_VALUE),1)
ifneq ($(MAP),E1M1)
$(error RAM_RENDER_ORDER=1 is currently validated only for MAP=E1M1)
endif
SPI_PROJECTILES ?= 1
else
ifeq ($(EPISODE1),1)
SPI_PROJECTILES ?= 1
else
SPI_PROJECTILES ?= 0
endif
endif
SPI_PROJECTILES_VALUE := $(if $(filter 1,$(strip $(SPI_PROJECTILES))),1,0)

ifeq ($(EXTERNAL_MAP_VALUE),1)
EXTERNAL_SUPPORT ?= 1
else ifeq ($(BSP_PVS_PRUNE_VALUE),1)
EXTERNAL_SUPPORT ?= 1
else ifneq ($(filter E1M2 E1M3 E1M6,$(MAP)),)
EXTERNAL_SUPPORT ?= 1
else
EXTERNAL_SUPPORT ?= 0
endif
ifeq ($(EXTERNAL_SUPPORT),1)
ifeq ($(strip $(SUPPORT_BASE_BIN)),)
$(error EXTERNAL_SUPPORT=1 is only available for bundled Jaguar Episode 1 maps)
endif
INFO = obj/gameinfo_external.properties
UZE_TARGET = $(SUPPORT_UZE)
EXTERNAL_OBJECTS = spiram.o pff.o diskio.o
EXTERNAL_DEPS = $(SUPPORT_BIN) $(INFO)
else
INFO = ../gameinfo.properties
UZE_TARGET = $(GAME).uze
EXTERNAL_OBJECTS =
EXTERNAL_DEPS =
endif

ifeq ($(CHAINLOAD),1)
ifneq ($(EPISODE1)$(EXTERNAL_MAP_VALUE),00)
$(error CHAINLOAD=1 requires EPISODE1=0 and EXTERNAL_MAP=0)
endif
INFO = ../flash_gameinfo.properties
UZE_TARGET = $(GAME).uze
EXTERNAL_OBJECTS = spiram.o doom_bootfs.o doom_sdfast.o DoomChain.o
EXTERNAL_DEPS = ../flash_data/doom_flash_assets.h
endif
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
SHADOW_KERNEL_DIR = obj/kernel_shadow
KERNEL_SHADOW_STAMP = $(SHADOW_KERNEL_DIR)/.doom_mode23_pointerflip
ACTIVE_KERNEL_DIR = $(SHADOW_KERNEL_DIR)
KERNEL_OPTIONS = -DVIDEO_MODE=23 -DINTRO_LOGO=0 -DVM23_ENABLE_TEXT=0 \
                 -DSOUND_CHANNEL_5_ENABLE=0 \
                 -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16 \
                 -DNO_EEPROM_FORMAT=1 -DTRUE_RANDOM_GEN=0 -DCONTROLLERS_VSYNC_READ=0
KERNEL_OPTIONS += -DDOOM_ADPCM_BUNDLE=$(ADPCM_BUNDLE) -DDOOM_ADPCM4=$(ADPCM4)
KERNEL_OPTIONS += -DDOOM_UZENET=$(UZENET)
ifeq ($(UZENET),1)
KERNEL_OPTIONS := $(filter-out -DUART=2,$(KERNEL_OPTIONS))
KERNEL_OPTIONS += -DUART=0
endif
ifeq ($(CHAINLOAD)$(CHAIN_LAUNCHER),10)
KERNEL_OPTIONS += -DVM23_SCANLINE_HOOK=1
endif
ifeq ($(ADPCM4),1)
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_CUSTOM -DCUSTOM_MIXER_FILE=\"audio/soundMixerSpiRamAdpcm4Stock.s\" -DNO_CHANNELS=1 -DCUSTOM_SOUND_MIXER=1 -DSCROLLING=0 -DAUDIO_OUT_HSYNC_CYCLES=224 -DAUDIO_OUT_VSYNC_CYCLES=62
else
KERNEL_OPTIONS += -DSOUND_MIXER=1
endif
ifeq ($(EXTERNAL_SUPPORT),1)
KERNEL_OPTIONS += -DDOOM_EXTERNAL_SUPPORT=1
else
KERNEL_OPTIONS += -DDOOM_EXTERNAL_SUPPORT=0
endif

KEYBOARD ?= 0
ifeq ($(KEYBOARD),1)
KERNEL_OPTIONS += -DWITH_KEYBOARD=1 -DWITH_LINK_CHAT=1
KEYBOARD_OBJECT = keyboard.o
KEYBOARD_DEP = ../keyboard.h
else
KERNEL_OPTIONS += -DWITH_KEYBOARD=0 -DWITH_LINK_CHAT=0
KEYBOARD_OBJECT =
KEYBOARD_DEP =
endif

FRAME_TICKS ?= 2

FPS_COUNTER ?= 0

VIEW_CACHE ?= 2
VIEW_CACHE_SIZE := $(if $(filter 2,$(strip $(VIEW_CACHE))),$(if $(filter 1,$(EPISODE1)),16,32),$(if $(filter 1,$(strip $(VIEW_CACHE))),16,0))
VIEW_CACHE_PROJECT := $(if $(filter 2,$(strip $(VIEW_CACHE))),1,0)

RENDER_PROFILE ?= 0
PROFILE_RASTER ?= 1
SEG_PROFILE_DETAIL ?= 0

LAZY_SEG_DECODE ?= 1
LAZY_SEG_DECODE_VALUE := $(if $(filter 1,$(strip $(LAZY_SEG_DECODE))),1,0)

APERTURE_BITSET ?= 1
APERTURE_BITSET_VALUE := $(if $(filter 1,$(strip $(APERTURE_BITSET))),1,0)

ifeq ($(EPISODE1),1)
SUBSECTOR_ORDER_CACHE ?= 0
else ifeq ($(BSP_PVS_PRUNE_VALUE),1)
SUBSECTOR_ORDER_CACHE ?= 0
else
SUBSECTOR_ORDER_CACHE ?= $(if $(filter E1M1 E1M8,$(MAP)),1,0)
endif
SUBSECTOR_ORDER_CACHE_VALUE := $(if $(filter 1,$(strip $(SUBSECTOR_ORDER_CACHE))),1,0)

SECTOR_PVS_CULL ?= 0
SECTOR_PVS_CULL_VALUE := $(if $(filter 1,$(strip $(SECTOR_PVS_CULL))),1,0)
ifeq ($(SECTOR_PVS_CULL_VALUE),1)
ifeq ($(MAP),E1M1)
PVS_SOURCE_HEADER = ../maps/doom_sector_pvs_e1m1.h
PVS_HEADER = obj/generated/doom_sector_pvs.h
else
$(error SECTOR_PVS_CULL=1 currently requires MAP=E1M1)
endif
else
PVS_SOURCE_HEADER =
PVS_HEADER =
endif

SUBSECTOR_PVS_CULL ?= 0
SUBSECTOR_PVS_CULL_VALUE := $(if $(filter 1,$(strip $(SUBSECTOR_PVS_CULL))),1,0)
ifeq ($(SUBSECTOR_PVS_CULL_VALUE),1)
ifeq ($(MAP),E1M1)
SUBSECTOR_PVS_HEADER = obj/generated/doom_subsector_pvs.h
else
$(error SUBSECTOR_PVS_CULL=1 currently requires MAP=E1M1)
endif
else
SUBSECTOR_PVS_HEADER =
endif
ifeq ($(BSP_PVS_PRUNE_VALUE)$(SUBSECTOR_PVS_CULL_VALUE),11)
$(error BSP_PVS_PRUNE and SUBSECTOR_PVS_CULL are alternate A/B paths; enable only one)
endif

SKY_SPECIAL ?= 0
SKY_SPECIAL_VALUE := $(if $(filter 1,$(strip $(SKY_SPECIAL))),1,0)

DIRECT_SINE256 ?= 1
DIRECT_SINE256_VALUE := $(if $(filter 1,$(strip $(DIRECT_SINE256))),1,0)

FINE_ANGLE1024 ?= 1
FINE_ANGLE1024_VALUE := $(if $(filter 1,$(strip $(FINE_ANGLE1024))),1,0)

FAST_HOTPATH ?= 1
FAST_HOTPATH_VALUE := $(if $(filter 1,$(strip $(FAST_HOTPATH))),1,0)

FAST_SEG_HOTPATH ?= $(if $(filter E1M1 E1M2 E1M3 E1M4 E1M5 E1M6 E1M8,$(MAP)),1,0)
FAST_SEG_HOTPATH_VALUE := $(if $(filter 1,$(strip $(FAST_SEG_HOTPATH))),1,0)
ifeq ($(FAST_SEG_HOTPATH_VALUE),1)
HOT_MAP_HEADER = obj/generated/doom_hot_map.h
else
HOT_MAP_HEADER =
endif

LINK_BAUD ?= 9600

CROSSHAIR ?= 1
ENEMY_STIPPLE ?= $(if $(filter undefined,$(origin ENEMY_FLICKER)),1,$(ENEMY_FLICKER))
AUTOAIM ?= 1

ifeq ($(EPISODE1),1)
TELEPORTS ?= 1
else ifneq ($(filter E1M4 E1M5 E1M8,$(MAP)),)
TELEPORTS ?= 1
else
TELEPORTS ?= 0
endif

SFX ?= $(if $(filter 1,$(strip $(RENDER_PROFILE))),0,1)
override MUSIC = $(ADPCM4)
ifeq ($(SFX),1)
KERNEL_OPTIONS += -DDOOM_ENABLE_SFX=1
else
KERNEL_OPTIONS += -DDOOM_ENABLE_SFX=0
endif
ifeq ($(MUSIC),1)
KERNEL_OPTIONS += -DDOOM_ENABLE_MUSIC=1
else
KERNEL_OPTIONS += -DDOOM_ENABLE_MUSIC=0
endif
ifneq ($(filter 1,$(SFX) $(MUSIC)),)
SOUND_OBJECT = DoomSounds.o
else
SOUND_OBJECT =
endif
ifeq ($(ADPCM4),1)
SOUND_OBJECT = DoomAdpcm.o DoomSpi.o
endif

ifneq ($(filter 1,$(SFX) $(MUSIC)),)
KERNEL_OPTIONS += -DNO_CHAN_EXPRESSION=1 -DNO_PC_TREMOLO=1 -DNO_PC_SLIDE=1 -DNO_PC_LOOP=1 -DSONG_SPEED=0
endif

COMMON = -mmcu=$(MCU)
INCLUDES = -I"$(ACTIVE_KERNEL_DIR)" -I"$(KERNEL_DIR)" -I".." -I"obj/generated"

CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os
CFLAGS += -fsigned-char -ffunction-sections -fdata-sections
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
EPISODE_LTO ?= 1
ifeq ($(EPISODE_LTO),1)
EPISODE_CFLAGS = -flto
EPISODE_LDFLAGS = -flto
else
EPISODE_CFLAGS =
EPISODE_LDFLAGS =
endif
PFF_SIZE_CFLAGS = -mcall-prologues -fno-inline-small-functions
COLD_SIZE_CFLAGS = -mcall-prologues -fno-inline-small-functions

BSP_BOUNDS_CULL ?= 0
FAST_BOUNDS_DEPTH ?= 0
ENTITY_INDEX ?= 0
HORIZONTAL_CLIP ?= 1
CFLAGS += -DDOOM_FAST_BOUNDS_DEPTH=$(FAST_BOUNDS_DEPTH) -DDOOM_ENTITY_INDEX=$(ENTITY_INDEX) -DDOOM_HORIZONTAL_CLIP=$(HORIZONTAL_CLIP)
CHAIN_SPI_NODES ?= 0
CHAIN_SPI_SEGS ?= 0
CFLAGS += -DDOOM_CHAIN_SPI_NODES=$(CHAIN_SPI_NODES) -DDOOM_CHAIN_SPI_SEGS=$(CHAIN_SPI_SEGS)
CFLAGS += $(KERNEL_OPTIONS) -DDOOM_BSP_BOUNDS_CULL=$(BSP_BOUNDS_CULL) -DDOOM_CHAINLOAD=$(CHAINLOAD) -DDOOM_CHAIN_LAUNCHER=$(CHAIN_LAUNCHER) -DDOOM_CHAIN_RECORD=$(CHAIN_RECORD) \
          -DDOOM_FRAME_TICKS=$(FRAME_TICKS) -DDOOM_MAP=$(MAP_ID) -DSERIAL_LINK_BAUD=$(LINK_BAUD)UL \
          -DDOOM_BLINK_CROSSHAIR=$(CROSSHAIR) -DDOOM_ENEMY_STIPPLE=$(ENEMY_STIPPLE) \
          -DDOOM_ENABLE_TELEPORTS=$(TELEPORTS) \
          -DDOOM_VERTICAL_AUTOAIM=$(AUTOAIM) -DDOOM_FPS_COUNTER=$(FPS_COUNTER) \
          -DDOOM_VIEW_CACHE_SIZE=$(VIEW_CACHE_SIZE) -DDOOM_VIEW_CACHE_PROJECT=$(VIEW_CACHE_PROJECT) \
          -DDOOM_RENDER_PROFILE=$(RENDER_PROFILE) -DDOOM_PROFILE_RASTER=$(PROFILE_RASTER) \
          -DDOOM_SEG_PROFILE_DETAIL=$(SEG_PROFILE_DETAIL) \
          -DDOOM_LAZY_SEG_DECODE=$(LAZY_SEG_DECODE_VALUE) \
          -DDOOM_APERTURE_BITSET=$(APERTURE_BITSET_VALUE) \
          -DDOOM_BSP_PVS_PRUNE=$(BSP_PVS_PRUNE_VALUE) -DDOOM_EXTERNAL_MAP=$(EXTERNAL_MAP_VALUE) -DDOOM_MULTI_LEVEL=$(EPISODE1) \
          -DDOOM_RAM_RENDER_ORDER=$(RAM_RENDER_ORDER_VALUE) -DDOOM_SPI_PROJECTILES=$(SPI_PROJECTILES_VALUE) \
          -DDOOM_SUBSECTOR_ORDER_CACHE=$(SUBSECTOR_ORDER_CACHE_VALUE) \
          -DDOOM_SECTOR_PVS_CULL=$(SECTOR_PVS_CULL_VALUE) \
          -DDOOM_SUBSECTOR_PVS_CULL=$(SUBSECTOR_PVS_CULL_VALUE) \
          -DDOOM_SKY_SPECIAL=$(SKY_SPECIAL_VALUE) \
          -DDOOM_DIRECT_SINE256=$(DIRECT_SINE256_VALUE) \
          -DDOOM_FINE_ANGLE1024=$(FINE_ANGLE1024_VALUE) \
          -DDOOM_FAST_HOTPATH=$(FAST_HOTPATH_VALUE) \
          -DDOOM_FAST_SEG_HOTPATH=$(FAST_SEG_HOTPATH_VALUE) \
          -DDOOM_FLASH_BSP_HOT=$(FLASH_BSP_HOT_VALUE)

ASMFLAGS = $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map -Wl,-gc-sections $(EPISODE_LDFLAGS)
FLASH_SIZE_OPT ?= 0
ifeq ($(FLASH_SIZE_OPT),1)
CFLAGS += -mcall-prologues -fno-inline-small-functions -fno-inline-functions-called-once
LDFLAGS += -mcall-prologues -fno-inline-small-functions -fno-inline-functions-called-once
endif

CFLAGS += $(SIZE_EXTRA)
LDFLAGS += $(SIZE_EXTRA)

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o \
          uzeboxSoundEngineCore.o uzeboxVideoEngine.o $(GAMEOBJ) \
          SerialLink.o NetworkWorkspace.o $(KEYBOARD_OBJECT) $(SOUND_OBJECT) $(EXTERNAL_OBJECTS)
ifeq ($(UZENET),1)
INCLUDES += -I$(UZENET_FIRMWARE)/client -I$(UZENET_FIRMWARE)/include
OBJECTS := $(filter-out SerialLink.o NetworkWorkspace.o,$(OBJECTS)) DoomUzenet.o un_uart_avr.o un_minimal_avr.o un_pad.o network_uart.o
endif
ifeq ($(ADPCM4),1)
OBJECTS := $(filter-out uzeboxSoundEngine.o,$(OBJECTS))
uzeboxSoundEngineCore.o: ../audio/soundMixerSpiRamAdpcm4Stock.s ../audio/generated/spiram_adpcm4_music_lut.inc ../audio/generated/spiram_adpcm4_aux_lut.inc
endif
LINKONLYOBJECTS =
LIBDIRS =
LIBS =

.PHONY: all clean size check-size runtime-data reference-data support-data e1m1 e1m2 e1m3 e1m4 e1m5 e1m6 e1m7 e1m8 e3m8 map01 map07 map32 maps jaguar-doom1-maps
ifeq ($(CHAINLOAD),1)
all: engine
else
all: adpcm
endif

.PHONY: engine catalog
engine: $(MAP_HEADER) $(EXTERNAL_DEPS) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(UZE_TARGET) size

catalog:
	$(MAKE) EPISODE1=1 CHAINLOAD=0 engine

runtime-data:
	@echo "Runtime map headers are pre-generated under ../maps/."
	@echo "Use tools/gen_runtime_map.py for optimized E1M1 or tools/gen_iwad_map.py for other IWAD maps."

maps: e1m1 e1m2 e1m3 e1m4 e1m5 e1m6 e1m7 e1m8 map01 map07 map32

jaguar-doom1-maps:
	@test -f "$(JAGUAR_WAD)" || (echo "Jaguar Doom regeneration requires doom_jaguar.wad at ../iwads/doom_jaguar.wad or JAGUAR_WAD=/path/to/file.wad"; exit 1)
	python3 ../tools/gen_iwad_map.py --layout $(JAGUAR_MAP_LAYOUT) --wad "$(JAGUAR_WAD)" --map MAP01 --display-name E1M1 --output ../maps/doom_map_e1m1.h --support-output ../data/doom_e1m1_support.bin --support-uze-name DWE1M1.UZE
	python3 ../tools/gen_iwad_map.py --layout $(JAGUAR_MAP_LAYOUT) --wad "$(JAGUAR_WAD)" --map MAP02 --display-name E1M2 --output ../maps/doom_map_e1m2.h --support-output ../data/doom_e1m2_support.bin --support-uze-name DWE1M2.UZE
	python3 ../tools/gen_iwad_map.py --layout $(JAGUAR_MAP_LAYOUT) --wad "$(JAGUAR_WAD)" --map MAP03 --display-name E1M3 --output ../maps/doom_map_e1m3.h --support-output ../data/doom_e1m3_support.bin --support-uze-name DWE1M3.UZE
	python3 ../tools/gen_iwad_map.py --layout $(JAGUAR_MAP_LAYOUT) --wad "$(JAGUAR_WAD)" --map MAP04 --display-name E1M4 --output ../maps/doom_map_e1m4.h --support-output ../data/doom_e1m4_support.bin --support-uze-name DWE1M4.UZE
	python3 ../tools/gen_iwad_map.py --layout $(JAGUAR_MAP_LAYOUT) --wad "$(JAGUAR_WAD)" --map MAP05 --display-name E1M5 --output ../maps/doom_map_e1m5.h --support-output ../data/doom_e1m5_support.bin --support-uze-name DWE1M5.UZE
	python3 ../tools/gen_iwad_map.py --layout $(JAGUAR_MAP_LAYOUT) --wad "$(JAGUAR_WAD)" --map MAP06 --display-name E1M6 --output ../maps/doom_map_e1m6.h --support-output ../data/doom_e1m6_support.bin --support-uze-name DWE1M6.UZE
	python3 ../tools/gen_iwad_map.py --layout $(JAGUAR_MAP_LAYOUT) --wad "$(JAGUAR_WAD)" --map MAP08 --display-name E1M8 --output ../maps/doom_map_e1m8.h --support-output ../data/doom_e1m8_support.bin --support-uze-name DWE1M8.UZE

support-data:
	@echo "Bundled support blobs live under ../data/."
	@echo "Run make jaguar-doom1-maps to regenerate them with the Jaguar WAD."

obj/gameinfo_external.properties: ../gameinfo.properties $(SUPPORT_BIN)
	@mkdir -p obj
	@grep -v -E '^(dependency|spiram)=' ../gameinfo.properties > $@
	@echo "spiram=128" >> $@
	@echo "dependency=$(SUPPORT_BIN)" >> $@

$(SUPPORT_BASE_BIN):
	@echo "Missing bundled support blob: $(SUPPORT_BASE_BIN)"
	@echo "Regenerate it with: make jaguar-doom1-maps JAGUAR_WAD=/path/to/doom_jaguar.wad"
	@false

e1m1:
	$(MAKE) MAP=E1M1 engine

e1m2:
	$(MAKE) MAP=E1M2 engine

e1m3:
	$(MAKE) MAP=E1M3 engine

e1m4:
	$(MAKE) MAP=E1M4 engine

e1m5:
	$(MAKE) MAP=E1M5 engine

e1m6:
	$(MAKE) MAP=E1M6 engine

e1m7:
	$(MAKE) MAP=E1M7 engine

e1m8:
	$(MAKE) MAP=E1M8 engine

e3m8:
	$(MAKE) MAP=E3M8 engine

map01:
	$(MAKE) MAP=MAP01 engine

map07:
	$(MAKE) MAP=MAP07 engine

map32:
	$(MAKE) MAP=MAP32 engine

../maps/doom_map_e3m8.h: ../tools/gen_iwad_map.py
	@test -f "$(E3M8_WAD)" || (echo "E3M8 requires a registered/Ultimate Doom IWAD. Put DOOM.WAD at ../iwads/DOOM.WAD or set E3M8_WAD=/path/to/DOOM.WAD"; exit 1)
	python3 ../tools/gen_iwad_map.py --wad "$(E3M8_WAD)" --map E3M8 --output $@

reference-data:
	python3 ../tools/gen_reference_frames.py --source ../../doom-master --output ../doom_reference_frames.h

$(KERNEL_SHADOW_STAMP): ../kernel_overrides/videoMode23/videoMode23.s ../kernel_overrides/videoMode23/doom_white_line.inc ../tools/prepare_mode23_shadow.py $(KERNEL_DIR)/uzebox.h
	@mkdir -p obj
	@python3 ../tools/prepare_mode23_shadow.py --kernel $(KERNEL_DIR) --shadow $(SHADOW_KERNEL_DIR) --asm ../kernel_overrides/videoMode23/videoMode23.s
	@touch $@

$(OBJECTS): $(KERNEL_SHADOW_STAMP)

uzeboxVideoEngineCore.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $(ACTIVE_KERNEL_DIR)/uzeboxVideoEngineCore.s -o $@

uzeboxSoundEngineCore.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $(ACTIVE_KERNEL_DIR)/uzeboxSoundEngineCore.s -o $@

uzeboxCore.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c $(ACTIVE_KERNEL_DIR)/uzeboxCore.c -o $@

uzeboxSoundEngine.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) $(COLD_SIZE_CFLAGS) -c $(ACTIVE_KERNEL_DIR)/uzeboxSoundEngine.c -o $@

uzeboxVideoEngine.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c $(ACTIVE_KERNEL_DIR)/uzeboxVideoEngine.c -o $@

spiram.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $(ACTIVE_KERNEL_DIR)/spiram.s -o $@

pff.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) $(PFF_SIZE_CFLAGS) -c $(ACTIVE_KERNEL_DIR)/petitfatfs/pff.c -o $@

diskio.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) $(PFF_SIZE_CFLAGS) -c $(ACTIVE_KERNEL_DIR)/petitfatfs/diskio.c -o $@

doom_bootfs.o: $(KERNEL_SHADOW_STAMP) ../doom_bootfs.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c ../doom_bootfs.s -o $@

doom_sdfast.o: $(KERNEL_SHADOW_STAMP) ../doom_sdfast.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c ../doom_sdfast.s -o $@

DoomChain.o: $(KERNEL_SHADOW_STAMP) ../DoomChain.c ../DoomChain.h ../flash_data/doom_flash_assets.h $(if $(filter 1,$(ADPCM_BUNDLE)),../audio/generated/doom_adpcm_assets.h)
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) $(COLD_SIZE_CFLAGS) -c ../DoomChain.c -o $@

obj/generated/.doom_bsp_pvs.stamp: $(MAP_HEADER) $(SUPPORT_BASE_BIN) ../tools/gen_bsp_pvs_support.py
	@mkdir -p obj/generated
	python3 ../tools/gen_bsp_pvs_support.py --input $(MAP_HEADER) --support-input $(SUPPORT_BASE_BIN) --output-header obj/generated/doom_bsp_pvs.h --output-support obj/generated/doom_support_pvs.bin
	@touch $@

obj/generated/doom_bsp_pvs.h obj/generated/doom_support_pvs.bin: obj/generated/.doom_bsp_pvs.stamp
	@test -f $@ || { rm -f obj/generated/.doom_bsp_pvs.stamp; $(MAKE) obj/generated/.doom_bsp_pvs.stamp; }

ifeq ($(EPISODE1),1)
WADS_DIR ?= ../wads
DOOM1_WAD ?= $(WADS_DIR)/DOOM.WAD
DOOM2_WAD ?= $(WADS_DIR)/DOOM2.WAD
FREEDM_WAD ?= $(WADS_DIR)/FREEDM.WAD
GOTHICDM_WAD ?= $(WADS_DIR)/GOTHICDM.WAD
DWANGO5_WAD ?= $(WADS_DIR)/DWANGO5.WAD
DWANGO6_WAD ?= $(WADS_DIR)/DWANGO6.WAD
PGRAW_WAD ?= $(WADS_DIR)/PG-RAW.WAD
REQUIEM_WAD ?= $(WADS_DIR)/REQUIEM.WAD
TNTBLOOD_WAD ?= $(WADS_DIR)/TNTBLOOD.WAD
STRIFE_WAD ?= $(WADS_DIR)/STRIFE1.WAD
DOOM64_WAD ?= $(WADS_DIR)/DOOM64.WAD
obj/generated/.doom_catalog.stamp: ../tools/gen_catalog.py ../tools/gen_episode_bundle.py ../tools/gen_iwad_map.py \
        ../maps/doom_map_e1m1.h ../maps/doom_map_e1m2.h ../maps/doom_map_e1m3.h ../maps/doom_map_e1m4.h \
        ../maps/doom_map_e1m5.h ../maps/doom_map_e1m6.h ../maps/doom_map_e1m7.h ../maps/doom_map_e1m8.h \
        ../data/doom_e1m1_support.bin ../data/doom_e1m2_support.bin ../data/doom_e1m3_support.bin ../data/doom_e1m4_support.bin \
        ../data/doom_e1m5_support.bin ../data/doom_e1m6_support.bin ../data/doom_e1m7_support.bin ../data/doom_e1m8_support.bin \
        $(DOOM1_WAD) $(DOOM2_WAD) $(FREEDM_WAD) $(GOTHICDM_WAD) $(DWANGO5_WAD) $(DWANGO6_WAD) $(PGRAW_WAD) $(REQUIEM_WAD) $(TNTBLOOD_WAD)
	@mkdir -p obj/generated/catalog
	python3 ../tools/gen_catalog.py \
	  --doom1-wad "$(DOOM1_WAD)" --doom2-wad "$(DOOM2_WAD)" --freedm-wad "$(FREEDM_WAD)" \
	  --gothicdm-wad "$(GOTHICDM_WAD)" --dwango5-wad "$(DWANGO5_WAD)" --dwango6-wad "$(DWANGO6_WAD)" \
	  --pgraw-wad "$(PGRAW_WAD)" --requiem-wad "$(REQUIEM_WAD)" --tntblood-wad "$(TNTBLOOD_WAD)" \
	  --base-map-dir ../maps --base-support-dir ../data \
	  --work-dir obj/generated/catalog \
	  --output-header obj/generated/doom_episode_map.h \
	  --output-bin obj/generated/doom_catalog.bin \
	  --manifest obj/generated/doom_catalog_manifest.json
	@touch $@

obj/generated/doom_episode_map.h obj/generated/doom_catalog.bin obj/generated/doom_catalog_manifest.json: obj/generated/.doom_catalog.stamp
	@test -f $@ || { rm -f obj/generated/.doom_catalog.stamp; $(MAKE) obj/generated/.doom_catalog.stamp; }
else
obj/generated/.doom_external_map.stamp: $(MAP_HEADER) $(SUPPORT_ACCEL_BIN) ../tools/gen_external_map.py
	@mkdir -p obj/generated
	python3 ../tools/gen_external_map.py --input $(MAP_HEADER) --support-input $(SUPPORT_ACCEL_BIN) --output-header obj/generated/doom_map_external.h --output-support obj/generated/doom_level_external.bin
	@touch $@

obj/generated/doom_map_external.h obj/generated/doom_level_external.bin: obj/generated/.doom_external_map.stamp
	@test -f $@ || { rm -f obj/generated/.doom_external_map.stamp; $(MAKE) obj/generated/.doom_external_map.stamp; }
endif

obj/generated/doom_hot_map.h: $(MAP_HEADER) ../tools/gen_hot_map.py
	@mkdir -p obj/generated
	python3 ../tools/gen_hot_map.py --input $(MAP_HEADER) --output $@

obj/generated/doom_flash_bsp_hot.h: $(MAP_HEADER) ../tools/gen_flash_bsp_hot.py
	@mkdir -p obj/generated
	python3 ../tools/gen_flash_bsp_hot.py --input $(MAP_HEADER) --output $@

obj/generated/doom_sector_pvs.h: $(PVS_SOURCE_HEADER)
	@mkdir -p obj/generated
	cp $(PVS_SOURCE_HEADER) $@

obj/generated/doom_subsector_pvs.h: $(MAP_HEADER) ../tools/gen_subsector_pvs.py
	@mkdir -p obj/generated
	python3 ../tools/gen_subsector_pvs.py --input $(MAP_HEADER) --output $@

$(GAMEOBJ): $(KERNEL_SHADOW_STAMP) $(GAME_SOURCE) ../DoomSounds.h ../doom_runtime_map.h $(MAP_HEADER) $(EXTERNAL_MAP_HEADER) $(FLASH_BSP_HOT_HEADER) $(HOT_MAP_HEADER) $(BSP_PVS_HEADER) $(PVS_HEADER) $(SUBSECTOR_PVS_HEADER) ../SerialLink.h $(KEYBOARD_DEP)
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) -c $(GAME_SOURCE) -o $@

SerialLink.o: $(KERNEL_SHADOW_STAMP) ../SerialLink.c ../SerialLink.h ../NetworkWorkspace.h
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) $(COLD_SIZE_CFLAGS) -c ../SerialLink.c -o $@

DoomUzenet.o: ../DoomUzenet.c ../DoomUzenet.h ../flash_data/doom_net_compat.h
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) $(COLD_SIZE_CFLAGS) -c $< -o $@
un_uart_avr.o: $(UZENET_FIRMWARE)/client/un_uart_avr.c
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) $(COLD_SIZE_CFLAGS) -c $< -o $@
un_pad.o: $(UZENET_FIRMWARE)/client/un_pad.c
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) -c $< -o $@
un_minimal_avr.o: $(UZENET_FIRMWARE)/client/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -x assembler-with-cpp -c $< -o $@
network_uart.o: ../net/network_uart.S ../net/network_uart.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -x assembler-with-cpp -c $< -o $@

NetworkWorkspace.o: $(KERNEL_SHADOW_STAMP) ../NetworkWorkspace.c ../NetworkWorkspace.h
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) -c ../NetworkWorkspace.c -o $@

DoomSounds.o: $(KERNEL_SHADOW_STAMP) ../DoomSounds.c ../DoomSounds.h $(MAP_HEADER)
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) $(COLD_SIZE_CFLAGS) -c ../DoomSounds.c -o $@

DoomAdpcm.o: $(KERNEL_SHADOW_STAMP) ../audio/DoomAdpcm.c ../audio/generated/doom_adpcm_assets.h
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) -c ../audio/DoomAdpcm.c -o $@

DoomSpi.o: $(KERNEL_SHADOW_STAMP) ../audio/DoomSpi.c ../audio/DoomSpi.h
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) -DDOOM_SPI_NATIVE=1 -c ../audio/DoomSpi.c -o $@

keyboard.o: $(KERNEL_SHADOW_STAMP) ../keyboard.c ../keyboard.h
	$(CC) $(INCLUDES) $(CFLAGS) $(EPISODE_CFLAGS) -c ../keyboard.c -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

PACKED_ROM_LIMIT ?= 61440

check-size: $(TARGET)
	@used=`avr-size -A $(TARGET) | awk '$$1==".text" || $$1==".data" || $$1==".bootloader" {s+=$$2} END {print s+0}'`; \
	 echo "Packed program bytes: $$used / $(PACKED_ROM_LIMIT)"; \
	 test $$used -le $(PACKED_ROM_LIMIT) || { echo "ERROR: $(GAME) uses $$used bytes; packed Uzebox limit is $(PACKED_ROM_LIMIT) bytes"; exit 1; }

$(UZE_TARGET): $(TARGET) $(GAME).hex check-size $(EXTERNAL_DEPS)
	$(UZEBIN_DIR)packrom $(GAME).hex $@ $(INFO)

AVRSIZEFLAGS := -A

size: $(TARGET)
	@echo
	@avr-size $(AVRSIZEFLAGS) $(TARGET)

.PHONY: wad-report
wad-report:
	python3 ../tools/analyze_wads.py --wads-dir "$(WADS_DIR)" --output ../wad-report.json

clean:
	-rm -rf obj uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o \
	        uzeboxSoundEngineCore.o uzeboxVideoEngine.o SerialLink.o NetworkWorkspace.o keyboard.o DoomSounds.o spiram.o pff.o diskio.o doom_bootfs.o doom_sdfast.o \
	        DoomWireframe_*.o DoomWireframe_*.elf DoomWireframe_*.hex \
	        DoomWireframe_*.eep DoomWireframe_*.lss DoomWireframe_*.map \
	        DoomWireframe_*.uze DWE1M*.UZE DOOM.UZE dep/*

-include $(shell mkdir -p dep 2>/dev/null) $(wildcard dep/*)

.PHONY: flash-bundle
FLASH_BOUNDS ?= 1
flash-bundle: adpcm

.PHONY: adpcm
adpcm:
	python3 ../tools/build_flash_bundle.py --fps $(FPS_COUNTER) --sfx $(SFX) --bounds $(FLASH_BOUNDS)
