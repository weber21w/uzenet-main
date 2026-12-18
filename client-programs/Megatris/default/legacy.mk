###############################################################################
# Makefile for Megatris
###############################################################################

## General flags
PROJECT = Megatris
GAME = Megatris
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO = ../gameinfo.properties
UZEBOX_ROOT ?= ../../../../uzebox-master
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
PYTHON ?= python3
GCONVERT ?= $(UZEBIN_DIR)/gconvert
MIDICONV ?= $(UZEBIN_DIR)/midiconv
MCONVERT ?= $(UZEBIN_DIR)/mconvert
AI_TRAINER ?= 0
TRAIN_TRIAL_PIECES ?= 320
TRAIN_EVAL_SEEDS ?= 1
TRAIN_DIRECT_SEEDS ?= 2
TRAIN_POP_SIZE ?= 8
TRAIN_ABSOLUTE_FLOOR_PERCENT ?= 90
TRAIN_BEST_CHECK_INTERVAL ?= 8

ifeq ($(AI_TRAINER),1)
PROJECT = MegatrisTrainer
GAME = MegatrisTrainer
TARGET = $(GAME).elf
endif

## Kernel settings: normal 60 Hz Mode 1 + 4-channel inline audio.
## The inline mixer avoids the 524-byte VSYNC mix buffer. Channel 5 is the
## optional PCM voice; Megatris uses only 3 wave voices + LFSR noise.
INTRO_LOGO ?= 0
KERNEL_OPTIONS  = -DVIDEO_MODE=1 -DINTRO_LOGO=$(INTRO_LOGO)
KERNEL_OPTIONS += -DMODE1_FAST_VSYNC=1 -DMAP_COMPRESSION=1
ifeq ($(AI_TRAINER),1)
# Genetic trainer is deliberately silent, but Mode 1 is timing-sensitive.
# Keep the exact stock 4-channel inline-mixer HSYNC path used by the normal
# game.  The trainer omits uzeboxSoundEngine.c and compiles all game-side
# music/SFX calls to no-ops, so no notes are ever started; the zeroed mixer
# channels therefore produce centered silence without changing scanline timing.
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DNO_EEPROM_FORMAT=1
else
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DMUSIC_ENGINE=STREAM -DSTREAM_MUSIC_RAM=0 -DSONG_SPEED=0
endif

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -mcall-prologues -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)
CFLAGS += -DAI_TRAINER=$(AI_TRAINER) -DTRAIN_TRIAL_PIECES=$(TRAIN_TRIAL_PIECES)
CFLAGS += -DTRAIN_EVAL_SEEDS=$(TRAIN_EVAL_SEEDS)
CFLAGS += -DTRAIN_DIRECT_SEEDS=$(TRAIN_DIRECT_SEEDS) -DTRAIN_POP_SIZE=$(TRAIN_POP_SIZE)
CFLAGS += -DTRAIN_ABSOLUTE_FLOOR_PERCENT=$(TRAIN_ABSOLUTE_FLOOR_PERCENT) -DTRAIN_BEST_CHECK_INTERVAL=$(TRAIN_BEST_CHECK_INTERVAL)

## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections -Wl,--relax

## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

## Objects that must be built in order to link
ifeq ($(AI_TRAINER),1)
# Keep the stock inline mixer core for exact Mode-1 HSYNC timing.  Omit only
# uzeboxSoundEngine.c: trainer-side song/SFX calls are compile-time no-ops.
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o $(GAME).o
else
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o $(GAME).o
endif
LINKONLYOBJECTS =
INCLUDES = -I"$(KERNEL_DIR)"

## Generated assets
GRAPHICS_SOURCE = ../data/graphics.png
GRAPHICS_XML = ../data/gconvert.xml
GRAPHICS_INC = ../data/graphics.inc

MUSIC_DIR = ../data/music
MUSIC_SOURCE_DIR = $(MUSIC_DIR)/source
MUSIC_GENERATED_DIR = $(MUSIC_DIR)/generated
MUSIC_CONFIG = $(MUSIC_DIR)/music-compression.cfg
MUSIC_COMPRESSED = $(MUSIC_GENERATED_DIR)/music-compressed.inc

TESTRISNT_MIDI = $(MUSIC_SOURCE_DIR)/testrisnt.mid
KOROBEINIKI_MIDI = $(MUSIC_SOURCE_DIR)/korobeiniki.mid
ENDING_MIDI = $(MUSIC_SOURCE_DIR)/ending.mid
TESTRISNT_STREAM = $(MUSIC_GENERATED_DIR)/testrisnt.inc
KOROBEINIKI_STREAM = $(MUSIC_GENERATED_DIR)/korobeiniki.inc
ENDING_STREAM = $(MUSIC_GENERATED_DIR)/ending.inc
MUSIC_STREAMS = $(TESTRISNT_STREAM) $(KOROBEINIKI_STREAM) $(ENDING_STREAM)

ifeq ($(AI_TRAINER),1)
RESOURCES = $(GRAPHICS_INC)
else
RESOURCES = $(GRAPHICS_INC) $(MUSIC_COMPRESSED)
endif

## Build
ifeq ($(AI_TRAINER),1)
all: trainer-build
trainer-build: verify-trainer $(RESOURCES) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss size
else
all: verify-ai verify-ai-strategy verify-fast-drop verify-gameplay verify-music-timing $(RESOURCES) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size
endif

.PHONY: assets graphics music recover-midi trainer trainer-build verify-trainer verify-ai verify-ai-strategy verify-fast-drop verify-gameplay verify-music-timing clean
trainer:
	$(MAKE) clean
	$(MAKE) AI_TRAINER=1 TRAIN_TRIAL_PIECES=$(TRAIN_TRIAL_PIECES) \
		TRAIN_EVAL_SEEDS=$(TRAIN_EVAL_SEEDS) TRAIN_DIRECT_SEEDS=$(TRAIN_DIRECT_SEEDS) TRAIN_POP_SIZE=$(TRAIN_POP_SIZE) \
		TRAIN_ABSOLUTE_FLOOR_PERCENT=$(TRAIN_ABSOLUTE_FLOOR_PERCENT) \
		TRAIN_BEST_CHECK_INTERVAL=$(TRAIN_BEST_CHECK_INTERVAL) trainer-build

verify-trainer:
	$(PYTHON) ../tools/verify_ai_trainer.py
assets: graphics music
graphics: $(GRAPHICS_INC)
music: $(MUSIC_COMPRESSED)
verify-ai:
	$(PYTHON) ../tools/verify_ai_frame_budget.py

verify-ai-strategy:
	$(PYTHON) ../tools/verify_ai_strategy.py

verify-fast-drop:
	$(PYTHON) ../tools/verify_fast_drop.py

verify-gameplay:
	$(PYTHON) ../tools/verify_gameplay_rules.py

verify-music-timing:
	$(PYTHON) ../tools/verify_music_timing.py

## Graphics: source PNG -> gconvert tiles/maps.
$(GRAPHICS_INC): $(GRAPHICS_SOURCE) $(GRAPHICS_XML) ../tools/append_restore_rows.py
	$(GCONVERT) $(GRAPHICS_XML)
	$(PYTHON) ../tools/append_restore_rows.py $(GRAPHICS_INC)

## Music: authoritative MIDI0 -> normal midiconv -> mconvert -> flash stream.
## The recovered MIDI is encoded at 120 PPQ / 240 BPM / 8 ticks per 60 Hz
## frame, matching midiconv's default factor of 30 exactly.  Do not pass -f:
## source timing is authoritative and runtime SONG_SPEED remains disabled.
$(TESTRISNT_STREAM): $(TESTRISNT_MIDI)
	@mkdir -p $(MUSIC_GENERATED_DIR)
	$(MIDICONV) -vsong_testrisnt $< $@

$(KOROBEINIKI_STREAM): $(KOROBEINIKI_MIDI)
	@mkdir -p $(MUSIC_GENERATED_DIR)
	$(MIDICONV) -vsong_korobeiniki $< $@

$(ENDING_STREAM): $(ENDING_MIDI)
	@mkdir -p $(MUSIC_GENERATED_DIR)
	$(MIDICONV) -vsong_ending $< $@

$(MUSIC_COMPRESSED): $(MUSIC_STREAMS) $(MUSIC_CONFIG)
	@mkdir -p $(MUSIC_GENERATED_DIR)
	$(MCONVERT) $(MUSIC_CONFIG)

## Forensic recovery from the original raw midiconv arrays.
## The legacy ending stream contains irrelevant initialization above channel 4.
## This 4-channel/no-PCM build discards every event above MIDI channel index 3.
recover-midi:
	$(PYTHON) ../tools/recover_music_midi0.py ../data/testrisnt.inc $(TESTRISNT_MIDI) --max-channel 3
	$(PYTHON) ../tools/recover_music_midi0.py ../data/Korobeiniki-3tracks.inc $(KOROBEINIKI_MIDI) --max-channel 3
	$(PYTHON) ../tools/recover_music_midi0.py ../data/ending.inc $(ENDING_MIDI) --max-channel 3
	$(PYTHON) ../tools/recover_music_midi0.py ../data/testrisnt_fast.inc $(MUSIC_SOURCE_DIR)/testrisnt_fast.mid --max-channel 3

## Compile Kernel files
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

## Compile game sources
ifeq ($(AI_TRAINER),1)
$(GAME).o: ../Megatris.c ../ai_trainer.h ../ai_trainer.inc $(GRAPHICS_INC)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
else
$(GAME).o: ../Megatris.c $(GRAPHICS_INC) $(MUSIC_COMPRESSED)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
endif

## Link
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

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}

## Clean generated build products. Source MIDI0 files remain authoritative.
clean:
	-rm -rf $(GRAPHICS_INC) $(MUSIC_GENERATED_DIR) $(OBJECTS) Megatris.* MegatrisTrainer.* dep/* *.uze

## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
