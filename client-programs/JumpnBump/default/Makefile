## Jump n' Bump Uzebox build
# Pass 20: exact full-detail bg.png + shared rabbit material sprites.
PROJECT = JumpnBump
.DEFAULT_GOAL := all
GAME = $(PROJECT)
MCU = atmega644
TARGET = $(GAME).elf
# Match the recorded native baseline and use its binutils for linked checks.
AVR_TOOLCHAIN ?= $(firstword $(wildcard $(HOME)/toolchains/avr-gcc-7.3/bin) $(wildcard $(HOME)/toolchains/avr-gcc-*/bin))
export PATH := $(if $(AVR_TOOLCHAIN),$(AVR_TOOLCHAIN):)$(PATH)
CC = $(if $(AVR_TOOLCHAIN),$(AVR_TOOLCHAIN)/avr-gcc,avr-gcc)
INFO = $(if $(filter 1,$(JNB_AUDIO)),../gameinfo_audio.properties,../gameinfo.properties)
ROM_BUILD := $(shell python3 ../../../uzenet-uzebox-client/tools/uzenet_rom_metadata.py ../official-rom.json --field build)
UZEBOX_ROOT ?= ../../../../uzebox-master
UZEBIN_DIR = $(UZEBOX_ROOT)/bin
KERNEL_DIR ?= ../kernel
UZENET_FIRMWARE ?= ../../../custom-firmware

# Pass 08 defaults to the scrolling Video Mode 18 migration.  Keep the old
# Mode-3 renderer available as `make legacy-mode3` while hardware bring-up is
# underway.
JNB_MODE18 ?= 1
JNB_LINK_CABLE ?= 0
JNB_LINK_ROLE ?= 0
JNB_UZENET ?= 1
JNB_AUDIO ?= $(JNB_MODE18)
JNB_ASM_GAME ?= 1
JNB_FAST_SPI_BULK ?= 1
JNB_EARLY_INPUT ?= 1
JNB_CONTROLLERS_8BIT ?= 1
JNB_SAVE_TEMPS ?= 0
JNB_ALL_ASM ?= 1
JNB_BOT_NAV ?= $(JNB_ALL_ASM)
JNB_BUTTERFLIES ?= 1
JNB_GAME_SPRITES_ONLY ?= $(JNB_BUTTERFLIES)
# The private kernel contains only this game's Mode-18 dependency closure.
ifeq ($(KERNEL_DIR),../kernel)
ifneq ($(JNB_MODE18),1)
$(error Private kernel is Mode-18-only; use an external full KERNEL_DIR and JNB_ALL_ASM=0 JNB_CONTROLLERS_8BIT=0 JNB_BUTTERFLIES=0 JNB_GAME_SPRITES_ONLY=0 for historical modes)
endif
endif
# Recheck the preparation window after waiting; bound idle network pumping.
JNB_STRICT_PREP ?= 1
JNB_PREP_ADMIT_LINES ?= 90
JNB_MODE18_STATIC_TEST ?= 0
JNB_M18_SYNC_STUB ?= 1
M18_LOADING_RASTER ?= 1
M18_VISIBLE_LINES ?= 168
M18_LOADING_LINES ?= $(M18_VISIBLE_LINES)
JNB_UART_RX_BUFFER_SIZE ?= 64
JNB_UART_TX_BUFFER_SIZE ?= 64
# These foreground-only choices keep the title and networking below the
# bootloader boundary. The scanline compositor keeps its proven build flags.
JNB_SIZE_FLAGS ?= -fno-move-loop-invariants -fno-tree-dominator-opts

ifeq ($(JNB_LINK_CABLE)$(JNB_UZENET),11)
$(error JNB_LINK_CABLE and JNB_UZENET are mutually exclusive)
endif

# Mode 18 tuning. Four independently positioned 16x16 rabbits can touch 3x3
# destination tiles apiece under fine X/Y scrolling, so 36 is the exact
# disjoint worst case already proven by the Mode-18 stress path.
M18_RAM_TILES ?= 36
M18_MAX_SPRITES ?= 4
M18_MAX_SPRITE_WIDTH ?= 16
M18_MAX_SPRITE_HEIGHT ?= 16
M18_DIRECT_ROW_STREAM ?= 1
M18_KEEP_RAM_TILES_LIST ?= 0
M18_SPRITE_MASKS ?= 1
M18_MASK16_ROW_CACHE ?= 1
M18_FAST_ROW_COMPOSITE ?= 1
M18_ASM_BLIT ?= 1
M18_ASM_FRAME ?= 1
M18_ALIGNED_MATERIAL_PALETTES ?= 1
M18_BYTE_STEP_RAM_ROWS ?= 1
M18_BYTE_STEP_SOURCE_ROWS ?= $(JNB_GAME_SPRITES_ONLY)
# Experimental runtime mask collector. Measured average savings do not yet
# improve the online deadline gate; retain rectangular production allocation.
M18_OPAQUE_CELLS ?= 0
M18_SPRITE_FLIPS ?= 1
M18_SPRITE_MATERIALS ?= 1
M18_DISPLAY_LIST ?= 1
M18_SPARSE_COLUMN_LIST ?= 1
M18_SPRITE_VIEW_MASKS ?= 1
M18_ROW_VRAM16 ?= 1
M18_MAX_SPLITS ?= 1

EMPTY:=
SPACE:= $(EMPTY) $(EMPTY)
SPACE_ESC:= \\$(SPACE)
MIX_PATH:= $(realpath ../data/sounds.inc)
MIX_PATH_ESC:= $(subst $(SPACE),$(SPACE_ESC),$(MIX_PATH))

ifeq ($(JNB_MODE18),1)
KERNEL_OPTIONS = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=videoModeRcProAm
KERNEL_OPTIONS += -DINTRO_LOGO=0 -DSCROLLING=0 -DCENTER_ADJUSTMENT=0
ifeq ($(JNB_M18_SYNC_STUB),1)
# Timing-only Mode-18 mixer: same 135/68-cycle kernel sync contract as the
# proven VSYNC path, but no 524-byte double audio buffer.
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_CUSTOM -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=135 -DAUDIO_OUT_VSYNC_CYCLES=68
else
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DSOUND_CHANNEL_5_ENABLE=0
endif
KERNEL_OPTIONS += -DMAX_SPRITES=0 -DRAM_TILES_COUNT=0 -DSPRITES_AUTO_PROCESS=0
KERNEL_OPTIONS += -DM18_RAM_TILES=$(M18_RAM_TILES) -DM18_MAX_SPRITES=$(M18_MAX_SPRITES)
KERNEL_OPTIONS += -DM18_MAX_SPRITE_WIDTH=$(M18_MAX_SPRITE_WIDTH) -DM18_MAX_SPRITE_HEIGHT=$(M18_MAX_SPRITE_HEIGHT)
KERNEL_OPTIONS += -DM18_DIRECT_ROW_STREAM=$(M18_DIRECT_ROW_STREAM) -DM18_KEEP_RAM_TILES_LIST=$(M18_KEEP_RAM_TILES_LIST)
KERNEL_OPTIONS += -DM18_SPRITE_MASKS=$(M18_SPRITE_MASKS) -DM18_MASK16_ROW_CACHE=$(M18_MASK16_ROW_CACHE) -DM18_SPRITE_FLIPS=$(M18_SPRITE_FLIPS) -DM18_SPRITE_MATERIALS=$(M18_SPRITE_MATERIALS)
KERNEL_OPTIONS += -DM18_FAST_ROW_COMPOSITE=$(M18_FAST_ROW_COMPOSITE)
KERNEL_OPTIONS += -DM18_ASM_BLIT=$(M18_ASM_BLIT)
KERNEL_OPTIONS += -DM18_ASM_FRAME=$(M18_ASM_FRAME)
KERNEL_OPTIONS += -DM18_ALIGNED_MATERIAL_PALETTES=$(M18_ALIGNED_MATERIAL_PALETTES)
KERNEL_OPTIONS += -DM18_BYTE_STEP_RAM_ROWS=$(M18_BYTE_STEP_RAM_ROWS)
KERNEL_OPTIONS += -DM18_BYTE_STEP_SOURCE_ROWS=$(M18_BYTE_STEP_SOURCE_ROWS)
KERNEL_OPTIONS += -DM18_OPAQUE_CELLS=$(M18_OPAQUE_CELLS)
KERNEL_OPTIONS += -DJNB_STRICT_PREP=$(JNB_STRICT_PREP)
KERNEL_OPTIONS += -DJNB_PREP_ADMIT_LINES=$(JNB_PREP_ADMIT_LINES)
KERNEL_OPTIONS += -DM18_DISPLAY_LIST=$(M18_DISPLAY_LIST) -DM18_SPRITE_VIEW_MASKS=$(M18_SPRITE_VIEW_MASKS) -DM18_MAX_SPLITS=$(M18_MAX_SPLITS)
KERNEL_OPTIONS += -DM18_SPARSE_COLUMN_LIST=$(M18_SPARSE_COLUMN_LIST) -DM18_ROW_VRAM16=$(M18_ROW_VRAM16)
# Keep the hardware-proven Mode-18 active-raster path explicit. These defaults
# exist in the mode sources too, but spelling them out here prevents a global
# kernel/project option from silently selecting a different timing path.
KERNEL_OPTIONS += -DRCPROAM_DIAG_240=1 -DRCPROAM_SPI_TILE_DIAG=0 -DRCPROAM_SPI_FLASH_TILES=1
KERNEL_OPTIONS += -DRCPROAM_ADPCM4=0 -DM18_ADPCM4=0 -DM18_AUDIO_PLAYBACK=0
# Pass 12: keep the SPI-free full-field fallback compiled into ordinary gameplay.
# Runtime sprite preparation rewrites the single-buffered Mode-18 scratch state;
# if that work reaches the next field, the renderer must not consume it halfway.
KERNEL_OPTIONS += -DM18_VISIBLE_LINES=$(M18_VISIBLE_LINES)
KERNEL_OPTIONS += -DM18_LOADING_RASTER=$(M18_LOADING_RASTER) -DM18_LOADING_LINES=$(M18_LOADING_LINES)
KERNEL_OPTIONS += -DNO_EEPROM_FORMAT=1 -DCONTROLLERS_VSYNC_READ=0
else
JNB_RAM_TILES_COUNT = 39
JNB_MAX_SPRITES = 23
KERNEL_OPTIONS = -DINTRO_LOGO=0 -DTRANSLUCENT_COLOR=0xCF
KERNEL_OPTIONS += -DVIDEO_MODE=3 -DRESOLUTION_EXT=1 -DVRAM_TILES_H=32 -DSCREEN_TILES_V=28 -DMAX_SPRITES=$(JNB_MAX_SPRITES) -DRAM_TILES_COUNT=$(JNB_RAM_TILES_COUNT)
KERNEL_OPTIONS += -DMUSIC_ENGINE=STREAM -DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=0 -DMIXER_WAVES=\"$(MIX_PATH_ESC)\"
endif

ifneq ($(filter 1,$(JNB_LINK_CABLE) $(JNB_UZENET)),)
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=$(JNB_UART_RX_BUFFER_SIZE) -DUART_TX_BUFFER_SIZE=$(JNB_UART_TX_BUFFER_SIZE)
KERNEL_OPTIONS += -DM18_DISPLAY_LIST_PGM=1
else
KERNEL_OPTIONS += -DUART=0
endif
KERNEL_OPTIONS += -DJNB_CONTROLLERS_8BIT=$(JNB_CONTROLLERS_8BIT)
KERNEL_OPTIONS += -DJNB_BUTTERFLIES=$(JNB_BUTTERFLIES) -DJNB_GAME_SPRITES_ONLY=$(JNB_GAME_SPRITES_ONLY)
KERNEL_OPTIONS += -DJNB_BOT_NAV=$(JNB_BOT_NAV)

DEMO_OPTIONS = -DJNB_MODE18=$(JNB_MODE18) -DJNB_LINK_CABLE=$(JNB_LINK_CABLE) -DJNB_LINK_ROLE=$(JNB_LINK_ROLE) -DJNB_UZENET=$(JNB_UZENET) -DJNB_MODE18_STATIC_TEST=$(JNB_MODE18_STATIC_TEST)
DEMO_OPTIONS += -DJNB_AUDIO=$(JNB_AUDIO) -DM18_FLASH_BG_FETCH=$(JNB_AUDIO)
DEMO_OPTIONS += -DJNB_ASM_GAME=$(JNB_ASM_GAME)
DEMO_OPTIONS += -DJNB_EARLY_INPUT=$(JNB_EARLY_INPUT)
ifeq ($(JNB_MODE18),0)
DEMO_OPTIONS += -DFORMAT_EEPROM=1
endif

COMMON = -mmcu=$(MCU)
CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char
CFLAGS += -DJNB_ROM_BUILD=$(ROM_BUILD)UL
CFLAGS += -flto -ffunction-sections -fdata-sections -ffreestanding -fomit-frame-pointer
CFLAGS += -DM18_SPRITE_PALETTE_PGM=1
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS) $(DEMO_OPTIONS) -mcall-prologues
# The reference Mode-18 build deliberately keeps top-level layout stable.
ifeq ($(JNB_MODE18),1)
CFLAGS += -fno-toplevel-reorder
endif
ASMFLAGS = $(COMMON) $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
HOT_CFLAGS = $(filter-out -flto,$(CFLAGS))
ifeq ($(JNB_SAVE_TEMPS),1)
CFLAGS += -save-temps=obj
HOT_CFLAGS += -save-temps=obj
endif

# IMPORTANT: do not link the cycle-counted Mode-18 raster with --relax.  GNU
# AVR linker relaxation can turn the deliberate absolute CALLs in the raster
# into shorter RCALLs.  The assembly explicitly pays for the 4-cycle CALL ABI,
# so relaxing those sites changes HSync-to-HSync and first-pixel timing.
LDFLAGS = -flto $(COMMON) -Wl,-Map=$(GAME).map -Wl,-gc-sections
ifeq ($(JNB_SAVE_TEMPS),1)
LDFLAGS += -save-temps=obj -Wl,-plugin-opt=-debug
endif
ifeq ($(JNB_MODE18),0)
LDFLAGS += -Wl,--relax
endif
ifeq ($(JNB_AUDIO),1)
# The sample ring owns the last page of SRAM: 256-aligned, which the line mixer's
# clock budget needs, with no padding. The stack starts right below it.
LDFLAGS += -Wl,--defsym=jnb_audio_ring=0x801000 -Wl,--defsym=__stack=0x800fff
endif

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom --set-section-flags=.eeprom="alloc,load" --change-section-lma .eeprom=0 --no-change-warnings

ifeq ($(JNB_MODE18),1)
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o spiram.o $(GAME).o rcproam_spivram_mode.o videoModeRcProAm.o
ifeq ($(M18_ASM_BLIT),1)
OBJECTS += m18_blit.o m18_background.o m18_collect.o m18_material_rows.o m18_allocate.o
OBJECTS += m18_frame.o
ifeq ($(JNB_AUDIO),1)
OBJECTS += m18_foreground.o m18_hot.o m18_background_setup.o m18_clip.o m18_restore.o m18_dispatch.o jnb_mix.o
endif
endif
ifeq ($(JNB_M18_SYNC_STUB),1)
OBJECTS += soundMixerM18Sync.o
else
OBJECTS += soundMixerVsyncControl.o
endif
INCLUDES = -I"$(KERNEL_DIR)" -I".." -I"../videoModeRcProAm" -I"../scanlineMixer"
else
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o $(GAME).o
INCLUDES = -I"$(KERNEL_DIR)"
endif
ifeq ($(JNB_LINK_CABLE),1)
OBJECTS += JnbLink.o
endif
ifeq ($(JNB_CONTROLLERS_8BIT),1)
OBJECTS += controllers8.o
endif
ifeq ($(JNB_UZENET),1)
OBJECTS += JnbUzeNet.o un_minimal_avr.o
ifeq ($(JNB_ASM_GAME),1)
OBJECTS += jnb_stream.o jnb_apply.o
OBJECTS += jnb_sample.o
ifeq ($(JNB_MODE18),1)
OBJECTS += jnb_prep.o
endif
ifeq ($(JNB_EARLY_INPUT),1)
OBJECTS += jnb_queue_input.o
endif
endif
INCLUDES += -I"$(UZENET_FIRMWARE)/client" -I"$(UZENET_FIRMWARE)/include"
endif

ifeq ($(JNB_AUDIO),1)
OBJECTS += JnbAudio.o jnb_bootfs.o jnb_diskio.o
INCLUDES += -I"../audio" -I"$(KERNEL_DIR)/petitfatfs"
endif

ifeq ($(JNB_ASM_GAME),1)
OBJECTS += jnb_core.o jnb_motion.o jnb_physics.o jnb_collision.o jnb_step.o jnb_bot.o jnb_input.o jnb_dispatch.o jnb_spring_vram.o jnb_hud_vram.o jnb_camera.o jnb_spawn.o
ifeq ($(JNB_BOT_NAV),1)
OBJECTS += jnb_bot_nav.o
endif
endif

RESOURCES = ../data/gameplay_bg.inc ../data/sprites.inc ../data/mode18_sprites.inc ../data/mode18_exact_bg.inc

ifeq ($(JNB_ALL_ASM),1)
include ../assembly/production.mk
endif

ifeq ($(JNB_BUTTERFLIES),1)
OBJECTS += jnb_butterfly.o jnb_butterfly_heads.o jnb_butterfly_motion.o
endif
jnb_butterfly.o: ../gameplay/jnb_butterfly.s
	$(CC) $(COMMON) -x assembler -c $< -o $@
jnb_butterfly_heads.o: ../gameplay/jnb_butterfly_heads.s
	$(CC) $(COMMON) -x assembler -c $< -o $@
jnb_butterfly_motion.o: ../gameplay/jnb_butterfly_motion.s
	$(CC) $(COMMON) -x assembler -c $< -o $@

.PHONY: assembly-profile
assembly-profile:
	@printf '%s\n' '$(KERNEL_OPTIONS) $(DEMO_OPTIONS) $(JNB_SIZE_FLAGS)'

all: $(RESOURCES) $(TARGET) timing-check memory-check $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

.PHONY: assets host-test validate timing-check music link-p1 link-p2 link-pair uzenet legacy-mode3 mode18 mode18-static mode18-buffered-sync clean
assets:
	python3 ../tools/build_assets.py
	python3 ../tools/build_butterflies.py

host-test:
	bash ../tests/run_host_tests.sh

validate: assets host-test
	python3 ../tests/validate_mode18_assets.py
	python3 ../tests/validate_mode18_timing.py
	python3 ../tests/validate_mode18_sparse_runs.py
	python3 ../tests/validate_mode18_pass15.py
	python3 ../tests/validate_mode18_pass16.py
	python3 ../tests/validate_mode18_pass17.py
	python3 ../tests/validate_mode18_pass18.py
	python3 ../tests/validate_mode18_pass20.py
	python3 ../tests/validate_mode18_pass21.py

timing-check: $(TARGET)
ifeq ($(JNB_MODE18),1)
	python3 ../tests/validate_mode18_linked_timing.py $(TARGET)
ifeq ($(M18_BYTE_STEP_SOURCE_ROWS),1)
	python3 ../tests/validate_source_row_alignment.py $(TARGET)
endif
ifeq ($(JNB_BOT_NAV),1)
	python3 ../tests/validate_bot_routes.py $(TARGET)
endif
else
	@echo "Mode-18 linked timing check skipped for legacy Mode 3."
endif

audio-assets music:
	python3 ../tools/build_audio.py --previews

audio-test: $(GAME).uze
	cd .. && cc -std=c99 -Wall -Wextra -Werror -O2 -Itests/audio_stubs -Itests/stubs tests/audio_harness.c -o tests/build/audio_test
	cd .. && tests/build/audio_test default/JUMPNBMP.UZE
	cd .. && cc -std=gnu99 -Wall -Wextra -Werror -O2 -Itests/audio_stubs -Itests/stubs tests/audio_feed_test.c -o tests/build/audio_feed_test
	cd .. && tests/build/audio_feed_test
	python3 ../tests/run_stream_asm.py $(GAME).elf

# Bare AVR test cartridge for the production blit/SPI assembly routines.
# blit_result=0xa5 and blit_cases=265868 indicate success in an AVR emulator.
.PHONY: avr-blit-test-rom
.PHONY: avr-game-core-test
avr-game-core-test:
	python3 ../tests/run_avr_game_core.py

avr-blit-test-rom: m18_blit.o m18_background.o m18_foreground_test.o jnb_mix.o spiram.o
	mkdir -p ../tests/build
	$(CC) $(COMMON) -Os ../tests/avr_blit_test.c m18_blit.o m18_background.o m18_foreground_test.o jnb_mix.o spiram.o -o ../tests/build/avr_blit_test.elf
	avr-objcopy -O binary ../tests/build/avr_blit_test.elf ../tests/build/avr_blit_test.bin

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
controllers8.o: $(KERNEL_DIR)/controllers8.S $(KERNEL_DIR)/defines.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

ifeq ($(JNB_MODE18),1)
spiram.o: $(KERNEL_DIR)/spiram.s ../tools/build_spi_bulk.py
ifeq ($(JNB_FAST_SPI_BULK),1)
	python3 ../tools/build_spi_bulk.py $< spiram_bulk.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c spiram_bulk.s -o $@
else
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
endif
m18_blit.o: ../videoModeRcProAm/m18_blit.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_collect.o: ../videoModeRcProAm/m18_collect.s ../videoModeRcProAm/m18_collect.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_material_rows.o: ../videoModeRcProAm/m18_material_rows.s ../videoModeRcProAm/m18_material_frame.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_allocate.o: ../videoModeRcProAm/m18_allocate.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_hot.o: ../videoModeRcProAm/m18_hot.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_foreground.o: ../videoModeRcProAm/m18_foreground.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_foreground_test.o: ../videoModeRcProAm/m18_foreground.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -DJNB_FOREGROUND_BENCHMARK=1 -c $< -o $@
jnb_mix.o: ../audio/jnb_mix.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_background.o: ../videoModeRcProAm/m18_background.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
rcproam_spivram_mode.o: ../rcproam_spivram_mode.c ../rcproam_spivram_mode.h ../videoModeRcProAm/m18_frame.h
	$(CC) $(INCLUDES) $(HOT_CFLAGS) -fno-move-loop-invariants -fstack-usage -c $< -o $@
videoModeRcProAm.o: ../videoModeRcProAm/videoMode.c ../videoModeRcProAm/videoMode.h ../rcproam_spivram_mode.h
	$(CC) $(INCLUDES) $(HOT_CFLAGS) -c $< -o $@
soundMixerVsyncControl.o: ../scanlineMixer/soundMixerVsyncControl.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
soundMixerM18Sync.o: ../scanlineMixer/soundMixerM18Sync.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
JnbAudio.o: ../audio/JnbAudio.c ../audio/JnbAudio.h ../data/audio/layout.h ../data/mode18_foreground_presence.inc
	$(CC) $(INCLUDES) $(filter-out -flto,$(CFLAGS)) -fstack-usage -c $< -o $@
jnb_bootfs.o: ../audio/jnb_bootfs.c ../audio/m18_bootfs.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
jnb_diskio.o: ../audio/jnb_diskio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
else
uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
endif

$(GAME).o: ../$(GAME).c ../$(GAME).h ../official-rom.json ../gameplay/jnb_camera.h ../gameplay/jnb_camera_ref.inc ../gameplay/jnb_camera_focus_ref.inc ../gameplay/jnb_spawn_ref.inc
	$(CC) $(INCLUDES) $(filter-out -flto,$(CFLAGS)) $(JNB_SIZE_FLAGS) -fstack-usage -c $< -o $@
JnbLink.o: ../JnbLink.c ../JnbLink.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
JnbUzeNet.o: ../JnbUzeNet.c ../JnbUzeNet.h ../network/jnb_stream.h ../network/jnb_sample.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
jnb_apply.o: ../network/jnb_apply.S ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

jnb_stream.o: ../network/jnb_stream.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_sample.o: ../network/jnb_sample.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_queue_input.o: ../network/jnb_queue_input.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_prep.o: ../gameplay/jnb_prep.S ../gameplay/jnb_prep.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_background_setup.o: ../videoModeRcProAm/m18_background_setup.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_clip.o: ../videoModeRcProAm/m18_clip.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
m18_dispatch.o: ../videoModeRcProAm/m18_dispatch.s ../videoModeRcProAm/m18_material_frame.inc
	$(CC) $(ASMFLAGS) -c -o $@ $<
m18_frame.o: ../videoModeRcProAm/m18_frame.S ../videoModeRcProAm/m18_frame.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

m18_restore.o: ../videoModeRcProAm/m18_restore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

jnb_core.o: ../gameplay/jnb_core.S ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_motion.o: ../gameplay/jnb_motion.S ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_physics.o: ../gameplay/jnb_physics.S ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_collision.o: ../gameplay/jnb_collision.S ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_step.o: ../gameplay/jnb_step.S ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_bot.o: ../gameplay/jnb_bot.S ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_bot_nav.o: ../gameplay/jnb_bot_nav.S ../gameplay/jnb_bot_routes.inc ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_input.o: ../gameplay/jnb_input.S ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_dispatch.o: ../gameplay/jnb_dispatch.S ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_hud_vram.o: ../gameplay/jnb_hud_vram.S ../gameplay/jnb_hud_vram.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_spawn.o: ../gameplay/jnb_spawn.S ../gameplay/jnb_core_abi.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
jnb_camera.o: ../gameplay/jnb_camera.S ../gameplay/jnb_camera.h ../gameplay/jnb_core_abi.h
	$(CC) $(ASMFLAGS) -c $< -o $@
jnb_spring_vram.o: ../gameplay/jnb_spring_vram.S ../gameplay/jnb_spring_vram.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

un_minimal_avr.o: $(UZENET_FIRMWARE)/client/un_minimal_avr.S ../tools/build_transport.py
	python3 ../tools/build_transport.py $< jnb_transport.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c jnb_transport.S -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@
%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0
%.lss: $(TARGET)
	avr-objdump -h -S $< > $@
AUDIO_BUNDLE = $(if $(filter 1,$(JNB_AUDIO)),../data/audio/sfx_pcm.bin ../data/audio/uzmod.bin ../data/mode18_row_vram.bin ../data/mode18_menu_vram.bin ../data/mode18_foreground.bin)
ifeq ($(JNB_AUDIO),1)
# Intermediate concatenated assets; deployment requires only JUMPNBMP.UZE.
$(GAME)-data.bin: ../tools/pack_audio_rom.py $(INFO) $(AUDIO_BUNDLE)
	python3 ../tools/pack_audio_rom.py $@ $(GAME)-bundle.properties $(INFO)
$(GAME)-bundle.properties: $(GAME)-data.bin
	@test -f $@ || python3 ../tools/pack_audio_rom.py $(GAME)-data.bin $@ $(INFO)
%.uze: $(GAME).hex $(GAME)-data.bin $(GAME)-bundle.properties
	$(UZEBIN_DIR)/packrom $(GAME).hex $@ $(GAME)-bundle.properties
	cp $@ JUMPNBMP.UZE
else
%.uze: $(GAME).hex $(INFO)
	$(UZEBIN_DIR)/packrom $(GAME).hex $@ $(INFO)
endif

size: $(TARGET)
	@echo
	@echo "JNB mode18=$(JNB_MODE18) link=$(JNB_LINK_CABLE) role=$(JNB_LINK_ROLE) uzenet=$(JNB_UZENET) syncstub=$(JNB_M18_SYNC_STUB) guard=$(M18_LOADING_RASTER)"
ifeq ($(JNB_MODE18),1)
	@echo "Mode18: 240x160 arena + 240x8 fixed HUD = $(M18_VISIBLE_LINES) active lines; RAM tiles=$(M18_RAM_TILES); 16-bit exact row-pointer SPI VRAM from bg.png"
else
	@echo "Mode3 fallback: RAM tiles=$(JNB_RAM_TILES_COUNT) sprites=$(JNB_MAX_SPRITES)"
endif
	@avr-size -C --mcu=$(MCU) $(TARGET)

mode18:
	$(MAKE) clean
	$(MAKE) JNB_MODE18=1 JNB_MODE18_STATIC_TEST=0 all
mode18-static:
	$(MAKE) clean
	$(MAKE) JNB_MODE18=1 JNB_MODE18_STATIC_TEST=1 all
mode18-buffered-sync:
	$(MAKE) clean
	$(MAKE) JNB_MODE18=1 JNB_M18_SYNC_STUB=0 all
legacy-mode3:
	$(MAKE) clean
	$(MAKE) JNB_MODE18=0 JNB_UZENET=0 all
link-p1:
	$(MAKE) clean
	$(MAKE) JNB_UZENET=0 JNB_LINK_CABLE=1 JNB_LINK_ROLE=0 all
	cp $(GAME).uze $(GAME)-link-p1.uze
link-p2:
	$(MAKE) clean
	$(MAKE) JNB_UZENET=0 JNB_LINK_CABLE=1 JNB_LINK_ROLE=1 all
	cp $(GAME).uze $(GAME)-link-p2.uze
link-pair:
	$(MAKE) link-p1
	$(MAKE) link-p2
uzenet:
	$(MAKE) clean
	$(MAKE) JNB_UZENET=1 JNB_LINK_CABLE=0 all
	cp $(GAME).uze $(GAME)-uzenet.uze

clean:
	-rm -rf *.o $(GAME).elf $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).map $(GAME).uze JUMPNBMP.UZE dep/*

-include $(shell mkdir -p dep 2>/dev/null) $(wildcard dep/*)

.PHONY: local online-test audio-assets audio-test memory-check
memory-check: $(TARGET)
	python3 ../tests/check_memory.py $(TARGET)

# Buffer sizes and kernel feature flags must agree in every linked object.
$(OBJECTS): Makefile
local:
	$(MAKE) clean
	$(MAKE) JNB_UZENET=0 JNB_LINK_CABLE=0 all
online-test:
	python3 ../tests/test_online_e2e.py
