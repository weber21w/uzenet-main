###############################################################################
# Block Attack for Uzebox
###############################################################################

PROJECT = BlockAttack
GAME = BlockAttack
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO = ../gameinfo.properties
.DEFAULT_GOAL := all

# Stock Uzebox kernel plus the local custom video-mode overlay.
UZEBOX_ROOT ?= ../../../../uzebox-master
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin/
SPLIT_SCROLL ?= 1
CUSTOM_VIDEO_MODE_PATH := blockattackMode20
START_SPEED ?= 1
PERF_DEBUG ?= 0
# The cartridge header is 512 bytes and does not occupy AVR application flash.
UZE_MAX_BYTES ?= 61952
SOUND ?= 1
MUSIC ?= 1
MOUSE ?= 1
MOUSE_STEP ?= 8
NETPLAY ?= 0
AI_WORK_BUDGET ?= 1
# Flash-for-speed compiler profile for the single hottest 50 ms clear/match
# routine.  Real ATmega644 measurement showed +724 bytes and a large CPU win,
# so it is now the release default.  Use make HOT_CLEAR_O2=0 for comparison.
HOT_CLEAR_O2 ?= 1
AI_EASY_THINK_MS ?= 30
AI_NORMAL_THINK_MS ?= 20
AI_HARD_THINK_MS ?= 10
AI_MOVE_L1_MS ?= 210
AI_MOVE_L2_MS ?= 155
AI_MOVE_L3_MS ?= 130
AI_MOVE_L4_MS ?= 105
AI_MOVE_L5_MS ?= 85
AI_MOVE_L6_MS ?= 65
AI_MOVE_L7_MS ?= 50
AI_MOVE_L8_MS ?= 40
AI_MOVE_L9_MS ?= 30

# Stock-Mode-3 fallback only: the title ROM can enter SINGLE, local VERSUS, or
# UZENET at runtime, so both cursors need RAM tiles when SPLIT_SCROLL=0.
CURSOR_RAM_TILES := 8

# The release profile uses the custom Mode 20 raster so P1/P2 can rise with
# independent 0..15-pixel fine Y phases.  It already renders the extended
# 30-tile/240-pixel width; gameplay now reserves x=0 and x=29 as NTSC-safe
# background gutters rather than expanding beyond that beam timing.
# Cursor corners are precomposited in ROM for this profile, so no Mode 3
# RAM-tile sprite compositor is required.
# SPLIT_SCROLL=0 remains as a conservative stock-Mode-3 fallback build.
ifeq ($(SPLIT_SCROLL),1)
VIDEO_OPTIONS = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=$(CUSTOM_VIDEO_MODE_PATH) \
	-DBA_STOCK_MODE3=0 -DBA_MODE3_CURSOR_SPRITES=0
else
VIDEO_OPTIONS = -DVIDEO_MODE=3 -DSCROLLING=0 -DVRAM_TILES_H=30 \
	-DVRAM_TILES_V=26 -DSCREEN_TILES_V=26 \
	-DRAM_TILES_COUNT=$(CURSOR_RAM_TILES) -DMAX_SPRITES=8 \
	-DSPRITES_AUTO_PROCESS=1 -DSPRITES_VSYNC_PROCESS=1 \
	-DRTLIST_ENABLE=1 -DRT_ALIGNED=0 \
	-DBA_STOCK_MODE3=1 -DBA_MODE3_CURSOR_SPRITES=1
endif

KERNEL_OPTIONS = $(VIDEO_OPTIONS) -DINTRO_LOGO=0 \
	-DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0 \
	-DTRUE_RANDOM_GEN=1 \
	-DBA_EXPERIMENTAL_SPLIT_SCROLL=$(SPLIT_SCROLL) \
	-DBA_DEFAULT_SPEED_LEVEL=$(START_SPEED) -DBA_PERF_DEBUG=$(PERF_DEBUG) \
	-DBA_AI_WORK_BUDGET=$(AI_WORK_BUDGET) \
	-DBA_HOT_CLEAR_O2=$(HOT_CLEAR_O2) \
	-DBA_AI_THINK_INTERVAL_EASY_MS=$(AI_EASY_THINK_MS)UL \
	-DBA_AI_THINK_INTERVAL_NORMAL_MS=$(AI_NORMAL_THINK_MS)UL \
	-DBA_AI_THINK_INTERVAL_HARD_MS=$(AI_HARD_THINK_MS)UL \
	-DBA_AI_MOVE_LEVEL1_MS=$(AI_MOVE_L1_MS)u \
	-DBA_AI_MOVE_LEVEL2_MS=$(AI_MOVE_L2_MS)u \
	-DBA_AI_MOVE_LEVEL3_MS=$(AI_MOVE_L3_MS)u \
	-DBA_AI_MOVE_LEVEL4_MS=$(AI_MOVE_L4_MS)u \
	-DBA_AI_MOVE_LEVEL5_MS=$(AI_MOVE_L5_MS)u \
	-DBA_AI_MOVE_LEVEL6_MS=$(AI_MOVE_L6_MS)u \
	-DBA_AI_MOVE_LEVEL7_MS=$(AI_MOVE_L7_MS)u \
	-DBA_AI_MOVE_LEVEL8_MS=$(AI_MOVE_L8_MS)u \
	-DBA_AI_MOVE_LEVEL9_MS=$(AI_MOVE_L9_MS)u

# Mouse support deliberately bypasses the stock kernel SNES-mouse reader.
# CONTROLLERS_VSYNC_READ=0 is required because ba_input_device.c performs the
# hardware-verified UzeVBP latch/clock transaction once per displayed frame.
# Do not add SNES_MOUSE=1: the extra 16 axis bits are clocked only after the
# normal 16-bit word reports the mouse signature.
ifeq ($(MOUSE),1)
KERNEL_OPTIONS += -DBA_ENABLE_MOUSE=1 -DCONTROLLERS_VSYNC_READ=0 \
	-DBA_MOUSE_COUNTS_PER_CELL=$(MOUSE_STEP)
else
KERNEL_OPTIONS += -DBA_ENABLE_MOUSE=0
endif

# Effects use one local 256-byte wave rather than the ~2.5 KB stock wave bank.
ifeq ($(SOUND),1)
KERNEL_OPTIONS += -DINCLUDE_DEFAULT_WAVES=1 \
	-DMIXER_WAVES=\"blockattack_waves.inc\" -DBA_ENABLE_SOUND=1 \
	-DNO_PC_TREMOLO=1 -DNO_PC_SLIDE=1 -DNO_PC_LOOP=1 -DNO_CHAN_EXPRESSION=1
else
KERNEL_OPTIONS += -DINCLUDE_DEFAULT_WAVES=0 -DBA_ENABLE_SOUND=0
endif
ifeq ($(SOUND)$(MUSIC),11)
KERNEL_OPTIONS += -DBA_ENABLE_MUSIC=1
else
KERNEL_OPTIONS += -DBA_ENABLE_MUSIC=0
endif

# Optional UzeNet/UART preparation. Normal builds remain network-free.
UZENET ?= 0
UZENET_BAUD ?= 38400
UZENET_RX_BUFFER_SIZE ?= 128
UZENET_TX_BUFFER_SIZE ?= 64
NETPLAY_ROLE ?= 1
NETPLAY_INPUT_DELAY ?= 3
ifeq ($(NETPLAY),1)
override UZENET = 1
endif
ifeq ($(UZENET),1)
KERNEL_OPTIONS += -DUART=1 \
	-DUART_RX_BUFFER_SIZE=$(UZENET_RX_BUFFER_SIZE) \
	-DUART_TX_BUFFER_SIZE=$(UZENET_TX_BUFFER_SIZE) \
	-DBA_ENABLE_UZENET=1 -DBA_UZENET_BAUD=$(UZENET_BAUD)UL
else
KERNEL_OPTIONS += -DBA_ENABLE_UZENET=0
endif
ifeq ($(NETPLAY),1)
KERNEL_OPTIONS += -DBA_ENABLE_NETPLAY=1 \
	-DBA_NETPLAY_ROLE=$(NETPLAY_ROLE) \
	-DBA_NETPLAY_INPUT_DELAY=$(NETPLAY_INPUT_DELAY)
else
KERNEL_OPTIONS += -DBA_ENABLE_NETPLAY=0
endif

COMMON = -mmcu=$(MCU)

CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections
CFLAGS += -fno-toplevel-reorder
CFLAGS += -MD -MP -MT $(*F).o -MF offline-dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)

ASMFLAGS = $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections,--relax
LDFLAGS += -T $(KERNEL_DIR)/uzebox_linkscript.x

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o
OBJECTS += uzeboxSoundEngineCore.o uzeboxVideoEngine.o
OBJECTS += main.o ba_input_device.o ba_game.o ba_particles.o ba_render.o ba_video.o ba_menu.o ba_sound.o
ifeq ($(UZENET),1)
OBJECTS += ba_uzenet.o
endif
ifeq ($(NETPLAY),1)
OBJECTS += ba_netplay.o
endif
OBJECTS += blockattack_tiles.o

# Changing UZENET changes kernel and frontend compile options.  This stamp
# forces a clean profile rebuild even when the caller omits `make clean`.
PROFILE_STAMP = .build-profile-uzenet-$(UZENET)-netplay-$(NETPLAY)-role-$(NETPLAY_ROLE)-delay-$(NETPLAY_INPUT_DELAY)-split-$(SPLIT_SCROLL)-speed-$(START_SPEED)-perf-$(PERF_DEBUG)-sound-$(SOUND)-music-$(MUSIC)-ai-$(AI_WORK_BUDGET)-hotclear-$(HOT_CLEAR_O2)-mouse-$(MOUSE)-mstep-$(MOUSE_STEP)-$(AI_EASY_THINK_MS)-$(AI_NORMAL_THINK_MS)-$(AI_HARD_THINK_MS)-moves-$(AI_MOVE_L1_MS)-$(AI_MOVE_L2_MS)-$(AI_MOVE_L3_MS)-$(AI_MOVE_L4_MS)-$(AI_MOVE_L5_MS)

$(PROFILE_STAMP):
	-rm -f .build-profile-uzenet-*
	@touch $@

$(OBJECTS): $(PROFILE_STAMP)

LINKONLYOBJECTS =
INCLUDES = -I"$(KERNEL_DIR)" -I"../kernel_patch" -I".." -I"../data"

validate: verify-video-mode verify-uzenet verify-netplay verify-mouse
	cd .. && ./tests/run_host_tests.sh

verify-video-mode:
	@if [ "$(SPLIT_SCROLL)" = "1" ]; then \
		test -f ../kernel_patch/$(CUSTOM_VIDEO_MODE_PATH)/videoMode.def.h || \
		{ echo "ERROR: missing custom videoMode.def.h"; exit 1; }; \
		$(CC) $(COMMON) $(INCLUDES) $(KERNEL_OPTIONS) -E -dM \
			-include defines.h -x c /dev/null 2>/dev/null | \
			grep -q '^#define BA_BLOCKATTACK_VIDEO_MODE 1$$' || \
		{ echo "ERROR: Block Attack custom video mode did not resolve from kernel_patch/$(CUSTOM_VIDEO_MODE_PATH)"; \
		  echo "       Check VIDEO_MODE_PATH/include-path collisions."; exit 1; }; \
	fi

verify-uzenet:
	@if [ "$(UZENET)" = "1" ]; then \
		case "$(UZENET_RX_BUFFER_SIZE)" in 32|64|128|256) ;; *) \
			echo "ERROR: UZENET_RX_BUFFER_SIZE must be 32, 64, 128, or 256"; exit 1;; esac; \
		case "$(UZENET_TX_BUFFER_SIZE)" in 32|64|128|256) ;; *) \
			echo "ERROR: UZENET_TX_BUFFER_SIZE must be 32, 64, 128, or 256"; exit 1;; esac; \
		if [ "$(UZENET_RX_BUFFER_SIZE)" -lt 31 ] || [ "$(UZENET_TX_BUFFER_SIZE)" -lt 31 ]; then \
			echo "ERROR: UzeNet buffers must hold one 31-byte game packet"; exit 1; \
		fi; \
	fi

verify-netplay:
	@if [ "$(NETPLAY)" = "1" ]; then \
		case "$(NETPLAY_ROLE)" in 1|2) ;; *) \
			echo "ERROR: NETPLAY_ROLE must be 1 (host) or 2 (guest)"; exit 1;; esac; \
		if [ "$(NETPLAY_INPUT_DELAY)" -lt 1 ] || [ "$(NETPLAY_INPUT_DELAY)" -gt 8 ]; then \
			echo "ERROR: NETPLAY_INPUT_DELAY must be 1..8 frames"; exit 1; \
		fi; \
	fi

verify-mouse:
	@if [ "$(MOUSE)" = "1" ]; then \
		if [ "$(MOUSE_STEP)" -lt 1 ] || [ "$(MOUSE_STEP)" -gt 127 ]; then \
			echo "ERROR: MOUSE_STEP must be 1..127 counts per logical cursor cell"; exit 1; \
		fi; \
	fi

all: verify-video-mode verify-uzenet verify-netplay verify-mouse $(PROFILE_STAMP) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size uze-size

# Optional; generated tile C/H files are checked in and normal builds do not
# require Python or Pillow.
tiles:
	python3 ../tools/generate_tiles.py

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s ../data/blockattack_waves.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

main.o: ../main.c ../ba_input_device.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ba_input_device.o: ../ba_input_device.c ../ba_input_device.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ba_game.o: ../ba_game.c ../ba_game.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ba_particles.o: ../ba_particles.c ../ba_particles.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ba_render.o: ../ba_render.c ../ba_render.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ba_video.o: ../ba_video.c ../ba_video.h ../data/blockattack_bg_maps.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ba_menu.o: ../ba_menu.c ../ba_menu.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ba_sound.o: ../ba_sound.c ../ba_sound.h ../ba_video.h ../data/blockattack_waves.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ba_uzenet.o: ../ba_uzenet.c ../ba_uzenet.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ba_netplay.o: ../ba_netplay.c ../ba_netplay.h ../ba_uzenet.h ../ba_game.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

blockattack_tiles.o: ../data/blockattack_tiles.c ../data/blockattack_tiles.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: $(GAME).hex $(INFO)
	$(UZEBIN_DIR)packrom $(GAME).hex $@ $(INFO)

# Match the normal Uzebox examples: always print the human-readable AVR
# Memory Usage report after a successful build.  This reports program and SRAM
# consumption against the selected MCU rather than the raw ELF section table.
AVRSIZEFLAGS := -C --mcu=$(MCU)

size: $(TARGET)
	@echo
	@avr-size $(AVRSIZEFLAGS) $(TARGET)
	python3 ../tools/check_size.py $(TARGET)

.PHONY: all clean size tiles validate verify-video-mode verify-uzenet verify-netplay verify-mouse
clean:
	-rm -rf $(OBJECTS) ba_uzenet.o ba_netplay.o $(GAME).* dep/* *.uze .build-profile-uzenet-*

# Imported dependencies refer to the old checkout; use a fresh directory.
-include $(shell mkdir -p offline-dep 2>/dev/null) $(wildcard offline-dep/*)

# Report the packed image (512-byte header plus 60 KiB application budget).
uze-size: $(GAME).uze
	@if [ -f "$(GAME).uze" ]; then \
		bytes=`wc -c < "$(GAME).uze"`; \
		echo "Packed UZE: $$bytes / $(UZE_MAX_BYTES) bytes"; \
		if [ "$$bytes" -gt "$(UZE_MAX_BYTES)" ]; then \
			echo "ERROR: $(GAME).uze exceeds the $(UZE_MAX_BYTES)-byte release limit"; \
			exit 1; \
		fi; \
	else \
		echo "Packed UZE: not produced; size guard skipped"; \
	fi

