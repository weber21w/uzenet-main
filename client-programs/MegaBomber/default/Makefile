###############################################################################
# Makefile for MegaBomber
###############################################################################

## General Flags
PROJECT = MegaBomber
MCU = atmega644
TARGET = MegaBomber.elf
# GCC14-PORT: toolchain selection.  Leave AVR_BIN empty to use the avr-* tools
# on PATH, or point it at another toolchain's bin directory (trailing slash),
# e.g.  make AVR_BIN=/opt/avr-gcc-14.1.0-x64-linux/bin/
AVR_BIN ?=
CC = $(AVR_BIN)avr-gcc
AVR_OBJCOPY = $(AVR_BIN)avr-objcopy
AVR_OBJDUMP = $(AVR_BIN)avr-objdump
AVR_SIZE = $(AVR_BIN)avr-size
# Python size/budget tools read this; stock GNU binutils lacks Atmel's -C/--mcu
# size format, so they use the portable -A listing instead.
export AVR_SIZE
# Temporary per-map UZEs must NOT carry the large composite dependency.
# The dependency is appended only once, when MAP0 is patched into the final
# self-contained release below.
INFO = $(if $(filter 1,$(ADPCM)),../gameinfo_adpcm4_map.properties,../gameinfo_midi_map.properties)
UZEBIN_DIR ?= ../../../bin/
MAP_PREFIX = $(if $(filter 1,$(ADPCM)),MB4MAP,MBRMAP)
UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE
MIDI_MAP_UZES = $(foreach n,0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28,MBRMAP$(n).UZE)
ADPCM4_MAP_UZES = $(foreach n,0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28,MB4MAP$(n).UZE)
MAP_UZES = $(if $(filter 1,$(ADPCM)),$(ADPCM4_MAP_UZES),$(MIDI_MAP_UZES))
ALL_MAP_UZES = $(MIDI_MAP_UZES) $(ADPCM4_MAP_UZES)
LEGACY_MAP_UZES = $(foreach n,0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28,MBMAP$(n).UZE)
# Pass 308 briefly used a separate cold-loader ROM.  These names are obsolete
# in the single-BASE architecture but can survive when a newer ZIP is unpacked
# over an older working tree, so release/clean targets scrub them explicitly.
LEGACY_LOADER_ARTIFACTS = MB4LOAD*.UZE MBLOAD*.UZE MegaBomberLoad* loader_main.o Makefile.loader

## Kernel settings
# Use the bundled MegaBomber kernel by default. Mixing this game with an
# arbitrary ../../../kernel can corrupt sprite layout and sound channel state.
# To experiment with an external patched kernel, pass KERNEL_DIR=... explicitly.
KERNEL_DIR ?= ../kernel
MB_SOUND_DIR = ../kernel
SOUND_CORE_DIR ?= $(KERNEL_DIR)
# Keep the full 36 Mode 3 RAM tiles in both editions.  The EX scanline mixer
# decodes directly from SPI RAM during HSync and allocates no decoded PCM ring.
MAX_SPRITES_COUNT ?= 31
RAM_TILES_COUNT ?= 36
STACK_DIAG ?= 0
ADPCM ?= 0
COPROC ?= 0
ADPCM4 := $(ADPCM)
# Release builds consume the 29 per-map UZEs as temporary inputs, then remove
# them after the self-contained composite has been verified.  Set
# KEEP_MAP_UZES=1 when inspecting/debugging individual map ROMs.
KEEP_MAP_UZES ?= 0
EEPROM_TRACE ?= 0
# Build-time AI isolation for exact flash/RAM measurement.  Unlike EEPROM_TRACE,
# NO_AI does not enable EEPROM diagnostics or otherwise perturb the release build.
NO_AI ?= 0
UART ?= 1
UART_RX_BUFFER_SIZE ?= 32
UART_TX_BUFFER_SIZE ?= 8
UART_BAUD_RATE ?= 9600
MB_NET_TEST ?= 0
MB_NET_DISTRIBUTED ?= 1
ifeq ($(MB_NET_TEST),1)
override UART = 1
override UART_BAUD_RATE = 9600
override UART_RX_BUFFER_SIZE = 64
endif

KERNEL_OPTIONS  = -DVIDEO_MODE=3 -DINTRO_LOGO=0 -DCENTER_ADJUSTMENT=0 -DMEGABOMBER_BASE_PARENT=1
ifeq ($(COPROC),1)
RAM_TILES_COUNT := 36
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_CUSTOM -DCUSTOM_SOUND_MIXER=1 -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DMEGABOMBER_ADPCM=1 -DMEGABOMBER_ADPCM4=1 -DMEGABOMBER_COPROC=1
KERNEL_OPTIONS += -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=176 -DAUDIO_OUT_VSYNC_CYCLES=62 -DUART=$(UART)
ifeq ($(UART),1)
KERNEL_OPTIONS += -DUART_RX_BUFFER_SIZE=$(UART_RX_BUFFER_SIZE) -DUART_TX_BUFFER_SIZE=$(UART_TX_BUFFER_SIZE) -DUART_BAUD_RATE=$(UART_BAUD_RATE)
endif
else ifeq ($(ADPCM),1)
RAM_TILES_COUNT := 36
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_CUSTOM -DCUSTOM_SOUND_MIXER=1 -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DMEGABOMBER_ADPCM=1 -DMEGABOMBER_ADPCM4=1
# EX owns the complete audio path.  Keep the stock wavetable disabled even if
# uzeboxSoundEngineCore.s is accidentally reintroduced later; the verifier
# below also rejects all stock MIDI/player/mixer symbols from the linked ELF.
KERNEL_OPTIONS += -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=224 -DAUDIO_OUT_VSYNC_CYCLES=62 -DUART=$(UART)
ifeq ($(UART),1)
KERNEL_OPTIONS += -DUART_RX_BUFFER_SIZE=$(UART_RX_BUFFER_SIZE) -DUART_TX_BUFFER_SIZE=$(UART_TX_BUFFER_SIZE) -DUART_BAUD_RATE=$(UART_BAUD_RATE)
endif
else
KERNEL_OPTIONS += -DMB_BELL_PITCH_CURVES=1 -DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=1 -DAUDIO_OUT_HSYNC_CYCLES=$(if $(filter 1,$(MB_NET_TEST)),240,176)
ifeq ($(MB_NET_TEST),1)
KERNEL_OPTIONS += -DUART=1 -DUART_RX_BUFFER_SIZE=$(UART_RX_BUFFER_SIZE) -DUART_TX_BUFFER_SIZE=$(UART_TX_BUFFER_SIZE) -DUART_BAUD_RATE=$(UART_BAUD_RATE)
endif
endif
KERNEL_OPTIONS += -DMB_NET_TEST=$(MB_NET_TEST) -DMB_NET_DISTRIBUTED=$(MB_NET_DISTRIBUTED)
KERNEL_OPTIONS += -DMAX_SPRITES=$(MAX_SPRITES_COUNT) -DRAM_TILES_COUNT=$(RAM_TILES_COUNT) -DSCREEN_TILES_V=22 -DVRAM_TILES_V=22 -DFIRST_RENDER_LINE=55 -DSTACK_DIAG=$(STACK_DIAG) -DEXTERNAL_MUSIC=1
# MegaBomber-specific kernel trimming. Several names mirror newer Uzebox flags;
# the bundled kernel also uses the MB-specific flags below to make the cuts real.
ifeq ($(EEPROM_TRACE),1)
KERNEL_OPTIONS += -DMB_DEBUG_EEPROM=1
else
KERNEL_OPTIONS += -DNO_EEPROM=1
endif
ifneq ($(filter 1,$(EEPROM_TRACE) $(NO_AI)),)
KERNEL_OPTIONS += -DMB_DISABLE_AI=1
endif
KERNEL_OPTIONS += -DNO_PC_LOOP=1 -DNO_PC_SLIDE=0 -DCONTROLLERS_VSYNC_READ=0
KERNEL_OPTIONS += -DMB_DRUM_ASM=1
KERNEL_OPTIONS += -DNO_RAM_PATCH=1 -DNO_PC_NOTE_UP=1 -DNO_PC_NOTE_DOWN=1 -DNO_PC_NOTE_HOLD=1
KERNEL_OPTIONS += -DNO_CHANNEL_ALLOC=1 -DNO_MIDI_VOLUME=1 -DNO_MIDI_EXPRESSION=1 -DNO_MIDI_TREMOLO_LEVEL=1
KERNEL_OPTIONS += -DNO_PATCH_WAVE_STATE=1 -DNO_PCM_PATCHES=1 -DONE_BYTE_MUSIC_DELTAS=1 -DMB_NOTE_RUNNING_STATUS=1
KERNEL_OPTIONS += -DNO_JOYPAD_DETECT=1 -DNO_SOFT_RESET=1 -DNO_BOOT_COLOR_ADJUST=1 -DNO_EXT_JOYPAD=1
##-DSCREEN_TILES_V=24 -DFIRST_RENDER_LINE=51
##KERNEL_OPTIONS += -DMIXER_CHAN4_TYPE=0

## Demo settings
MAP ?= 0
DEMO_OPTIONS = -DMAP=$(MAP)

MAP_DIR = ../data/graphics/map$(MAP)

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fdata-sections 
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d 
CFLAGS += $(KERNEL_OPTIONS)
CFLAGS += $(DEMO_OPTIONS)
CFLAGS += -mcall-prologues
# Size flags.  -mrelax lets the linker shrink CALL/JMP to RCALL/RJMP when the
# target is in range (~300 B/map).  -mstrict-X keeps GCC from using X as a
# general pointer (cheaper code on AVR, ~30-300 B/map).
CFLAGS += -mrelax -mstrict-X
# Use whole-program LTO for every audio backend so MIDI / ADPCM4 builds
# are optimized on equal terms.  Timing/ABI-sensitive uzeboxCore.o and
# bootfs.o still explicitly filter -flto in their individual compile rules.
CFLAGS += -flto

## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2
# CYCLE SAFETY: hand-written kernel/mixer assembly is cycle-counted.  RCALL and
# RJMP take one cycle less than CALL/JMP, so the linker must never relax it.
# -mno-link-relax makes gas emit no relaxable relocations for .s files, so only
# C code is relaxed.  (Must come after CFLAGS, which carries -mrelax.)
ASMFLAGS += -Wa,-mno-link-relax

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=MegaBomber.map 
LDFLAGS += -Wl,-gc-sections 
# Match C compilation: all backends use the LTO linker plugin.
LDFLAGS += -flto
LDFLAGS += -mrelax


## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom



## Objects that must be built in order to link
COMMON_OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o bootlib_min.o spiram.o bootfs.o main.o previewstream.o
MIDI_AUDIO_OBJECTS = uzeboxSoundEngine.o uzeboxSoundEngineCore.o musicstream.o
ADPCM4_AUDIO_OBJECTS = soundMixerSpiRamAdpcm4.o adpcm4_audio.o
UART_OBJECTS = $(if $(filter 1,$(UART)),uart_ring.o,)
ifeq ($(ADPCM),1)
OBJECTS = $(COMMON_OBJECTS) $(ADPCM4_AUDIO_OBJECTS) $(UART_OBJECTS)
else
OBJECTS = $(COMMON_OBJECTS) $(MIDI_AUDIO_OBJECTS)
ifeq ($(MB_NET_TEST),1)
OBJECTS += $(UART_OBJECTS)
endif
endif
ifeq ($(MB_NET_TEST),1)
OBJECTS += un_minimal_avr.o
endif

## Objects explicitly added by the user
LINKONLYOBJECTS = 

## Include Directories
INCLUDES = -I"$(KERNEL_DIR)" 
SOUND_INCLUDES = -I"$(MB_SOUND_DIR)" -I"$(KERNEL_DIR)" 

## Build
PREVIEW_DATS = PREVIEW0.DAT PREVIEW1.DAT PREVIEW2.DAT PREVIEW3.DAT PREVIEW4.DAT PREVIEW5.DAT PREVIEW6.DAT PREVIEW7.DAT PREVIEW8.DAT PREVIEW9.DAT PREV10.DAT PREV11.DAT PREV12.DAT PREV13.DAT PREV14.DAT PREV15.DAT PREV16.DAT PREV17.DAT PREV18.DAT PREV19.DAT PREV20.DAT PREV21.DAT PREV22.DAT PREV23.DAT PREV24.DAT PREV25.DAT PREV26.DAT PREV27.DAT PREV28.DAT

# A plain `make` produces the two supported self-contained release editions:
# MGABMBER.UZE (MIDI, 128K SPI RAM) and MGABMB4X.UZE (4-bit ADPCM, 4 MiB).
# The removed all-2-bit ADPCM backend is no longer a build option.
all: release-both

.PHONY: all release-both release release-adpcm release-adpcm-debug release-adpcm4 bundle-midi bundle-adpcm bundle-adpcm4 intro-midi intro-adpcm4 loading-test single uze sdassets maps clean-build clean-map verify-adpcm4-objects verify-adpcm4-elf validate-adpcm4 backend-size backend-size-critical
release-both:
	$(MAKE) ADPCM=0 release
	$(MAKE) ADPCM=1 release-adpcm4
	python3 ../tools/verify_release_pair.py MGABMBER.UZE MGABMB4X.UZE

release bundle-midi: ADPCM=0
release-adpcm release-adpcm4 bundle-adpcm bundle-adpcm4: ADPCM=1

release: bundle-midi
release-adpcm: bundle-adpcm4
release-adpcm4: bundle-adpcm4
bundle-adpcm: bundle-adpcm4

# Temporary diagnostic build of the surviving ADPCM4 backend.
release-adpcm-debug:
	$(MAKE) ADPCM=1 EEPROM_TRACE=1 bundle-adpcm4

bundle-midi: maps intro-midi
	@find . -maxdepth 1 -type f -name '[[]MBRMAP*.UZE]' -delete
	@rm -f MGBMIDI.DAT MGABMBER.UZE $(LEGACY_LOADER_ARTIFACTS)
	python3 ../tools/build_uze_bundle.py --output MGBMIDI.DAT --maps-dir . --map-prefix MBRMAP --intro-parent --music MUSIC.DAT --trophy TROPHY.DAT --previews-dir . --setup SETUP.DAT
	cp MBINTRO.UZE mbintro_patch.uze
	$(UZEBIN_DIR)packrom mbintro_patch.uze MGABMBER.UZE ../gameinfo_midi.properties
	rm -f mbintro_patch.uze
	python3 ../tools/verify_bundle_identity.py MGABMBER.UZE --maps-dir . --map-prefix MBRMAP --intro-parent --parent-uze MBINTRO.UZE
	rm -f MBINTRO.UZE
	@if [ "$(KEEP_MAP_UZES)" != "1" ]; then rm -f $(MIDI_MAP_UZES); echo 'Removed temporary MBRMAP0..28.UZE records; MGABMBER.UZE is self-contained.'; fi

intro-midi:
	$(MAKE) -f Makefile.intro ADPCM=0 clean
	$(MAKE) -f Makefile.intro ADPCM=0 all

intro-adpcm4:
	$(MAKE) -f Makefile.intro ADPCM=1 clean
	$(MAKE) -f Makefile.intro ADPCM=1 all

# Isolated Mode-1 raster test.  This does not build maps or the release bundle.
loading-test:
	$(MAKE) -f Makefile.loadingtest clean
	$(MAKE) -f Makefile.loadingtest all
	@echo 'Run: ./cuzebox.exe MBLOADTEST.UZE'

bundle-adpcm4:
	@rm -f MB4ADPCM.DAT MGB4ADPC.DAT MGABMB4X.UZE MB4INTRO.UZE $(LEGACY_LOADER_ARTIFACTS)
	@find . -maxdepth 1 -type f -name '[[]MB4MAP*.UZE]' -delete
	$(MAKE) ADPCM=1 maps
	$(MAKE) ADPCM=1 MB4ADPCM.DAT
	$(MAKE) ADPCM=1 validate-adpcm4
	$(MAKE) ADPCM=1 verify-adpcm4-elf
	$(MAKE) intro-adpcm4
	python3 ../tools/build_uze_bundle.py --output MGB4ADPC.DAT --maps-dir . --map-prefix MB4MAP --intro-parent --no-midi --trophy TROPHY.DAT --previews-dir . --setup SETUP.DAT --adpcm MB4ADPCM.DAT
	cp MB4INTRO.UZE mb4intro_patch.uze
	$(UZEBIN_DIR)packrom mb4intro_patch.uze MGABMB4X.UZE ../gameinfo_adpcm4.properties
	rm -f mb4intro_patch.uze
	python3 ../tools/verify_release_adpcm_tail.py MGABMB4X.UZE MB4ADPCM.DAT
	python3 ../tools/verify_bundle_identity.py MGABMB4X.UZE --maps-dir . --map-prefix MB4MAP --intro-parent --parent-uze MB4INTRO.UZE
	@python3 -c "import struct; b=open('MGABMB4X.UZE','rb').read(512); d=struct.unpack_from('<I',b,0x195)[0]; assert d>0, 'MGABMB4X.UZE has no dependency'; print('Final MGABMB4X.UZE dependency:',d,'bytes')"
	@test -s MGABMB4X.UZE || { echo 'ERROR: final MGABMB4X.UZE was not created'; exit 1; }
	rm -f MB4INTRO.UZE
	@echo 'Built MGABMB4X.UZE: INTRO parent + 29 maps + fully preloaded 4 MiB ADPCM image.'
	@ls -l MGABMB4X.UZE
	@if [ "$(KEEP_MAP_UZES)" != "1" ]; then rm -f $(ADPCM4_MAP_UZES); echo 'Removed temporary MB4MAP0..28.UZE records; MGABMB4X.UZE is self-contained.'; fi

single: $(TARGET) MegaBomber.hex MegaBomber.lss $(UZE_TARGET) size

uze: $(UZE_TARGET)

SD_AUDIO_ASSETS = $(if $(filter 1,$(ADPCM)),,MUSIC.DAT)
sdassets: $(SD_AUDIO_ASSETS) TROPHY.DAT SETUP.DAT $(PREVIEW_DATS)

# Build twenty-nine temporary gameplay UZEs. Each contains a 512-byte UZE header
# plus a program image of at most 60 KiB; build_uze_bundle.py pads every record
# to exactly 61,952 bytes (121 sectors). Both editions use a dedicated Mode-1
# BASE/title parent and embed MAP0..28 behind it.
# Release targets remove these temporary files after verification unless
# KEEP_MAP_UZES=1; the `maps` target itself deliberately retains them.
# Objects must be rebuilt between MAP values because MAP is a compile-time
# option. clean-map removes only the current map's build products/UZE, leaving
# already-completed MBRMAPn/MB4MAPn UZE files intact until the full set is finished.
maps:
	@rm -f $(LEGACY_MAP_UZES)
	$(MAKE) MAP=0 clean-map
	$(MAKE) MAP=0 single
	$(MAKE) MAP=1 clean-map
	$(MAKE) MAP=1 single
	$(MAKE) MAP=2 clean-map
	$(MAKE) MAP=2 single
	$(MAKE) MAP=3 clean-map
	$(MAKE) MAP=3 single
	$(MAKE) MAP=4 clean-map
	$(MAKE) MAP=4 single
	$(MAKE) MAP=5 clean-map
	$(MAKE) MAP=5 single
	$(MAKE) MAP=6 clean-map
	$(MAKE) MAP=6 single
	$(MAKE) MAP=7 clean-map
	$(MAKE) MAP=7 single
	$(MAKE) MAP=8 clean-map
	$(MAKE) MAP=8 single
	$(MAKE) MAP=9 clean-map
	$(MAKE) MAP=9 single
	$(MAKE) MAP=10 clean-map
	$(MAKE) MAP=10 single
	$(MAKE) MAP=11 clean-map
	$(MAKE) MAP=11 single
	$(MAKE) MAP=12 clean-map
	$(MAKE) MAP=12 single
	$(MAKE) MAP=13 clean-map
	$(MAKE) MAP=13 single
	$(MAKE) MAP=14 clean-map
	$(MAKE) MAP=14 single
	$(MAKE) MAP=15 clean-map
	$(MAKE) MAP=15 single
	$(MAKE) MAP=16 clean-map
	$(MAKE) MAP=16 single
	$(MAKE) MAP=17 clean-map
	$(MAKE) MAP=17 single
	$(MAKE) MAP=18 clean-map
	$(MAKE) MAP=18 single
	$(MAKE) MAP=19 clean-map
	$(MAKE) MAP=19 single
	$(MAKE) MAP=20 clean-map
	$(MAKE) MAP=20 single
	$(MAKE) MAP=21 clean-map
	$(MAKE) MAP=21 single
	$(MAKE) MAP=22 clean-map
	$(MAKE) MAP=22 single
	$(MAKE) MAP=23 clean-map
	$(MAKE) MAP=23 single
	$(MAKE) MAP=24 clean-map
	$(MAKE) MAP=24 single
	$(MAKE) MAP=25 clean-map
	$(MAKE) MAP=25 single
	$(MAKE) MAP=26 clean-map
	$(MAKE) MAP=26 single
	$(MAKE) MAP=27 clean-map
	$(MAKE) MAP=27 single
	$(MAKE) MAP=28 clean-map
	$(MAKE) MAP=28 single
	$(MAKE) MAP=0 sdassets

# Hard backend guards for the surviving ADPCM4 release.
verify-adpcm4-objects verify-adpcm4-elf: ADPCM=1	python3 ../tools/validate_pass316_mode1_release_raster.py

verify-adpcm4-objects:
	@test -z "$(filter $(MIDI_AUDIO_OBJECTS),$(OBJECTS))" || { echo 'ERROR: MIDI audio object present in ADPCM4 OBJECTS'; exit 1; }
	@test "$(filter $(ADPCM4_AUDIO_OBJECTS),$(OBJECTS))" = "$(ADPCM4_AUDIO_OBJECTS)" || { echo 'ERROR: ADPCM4 OBJECTS missing hybrid backend'; exit 1; }
verify-adpcm4-elf: verify-adpcm4-objects MegaBomber.elf
	@echo 'Verified ADPCM4 hybrid backend object selection.'

## Compile Kernel files
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s $(KERNEL_DIR)/videoMode3/videoMode3core.s $(KERNEL_DIR)/videoMode3/foreground_mask.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxSoundEngineCore.o: $(SOUND_CORE_DIR)/uzeboxSoundEngineCore.s $(if $(filter 1,$(MB_NET_TEST)),$(SOUND_CORE_DIR)/midi_uart.inc,) ../data/midi_waves.inc $(SOUND_CORE_DIR)/data/steptable.inc
	$(CC) -I"$(SOUND_CORE_DIR)" $(ASMFLAGS) -c  $<

ADPCM4_LUTS = ../scanlineMixer/generated/spiram_adpcm4_music_lut.inc ../scanlineMixer/generated/spiram_adpcm4_aux_lut.inc
$(ADPCM4_LUTS): ../tools/build_adpcm4_luts.py ../tools/adpcm_codec.py
	python3 ../tools/build_adpcm4_luts.py --out-dir ../scanlineMixer/generated

soundMixerSpiRamAdpcm4.o: ../scanlineMixer/soundMixerSpiRamAdpcm4.s $(ADPCM4_LUTS)
	$(CC) $(INCLUDES) -I".." -I"../scanlineMixer" $(ASMFLAGS) -c $< -o $@

adpcm4_audio.o: ../adpcm4_audio.c ../adpcm_audio.h ../adpcm_song_ids.h ../adpcm_cache_ids.h ../adpcm_sfx_ids.h ../adpcm_voice_ids.h ../data/adpcm4_music.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

# Do not LTO the low-level kernel startup TU.  It contains naked .init3/.init8
# functions (wdt_init/Initialize) entered by the AVR startup sequence rather than
# ordinary C calls.  Whole-program LTO of this TU caused immediate bad-HSYNC
# startup failures even though it reduced flash size.  The rest of EX can still
# use LTO and retain nearly all of the size win.
uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(filter-out -flto,$(CFLAGS)) -c  $<

uzeboxSoundEngine.o: $(MB_SOUND_DIR)/uzeboxSoundEngine.c ../musicstream.h ../data/music_stream.inc
	$(CC) $(SOUND_INCLUDES) $(CFLAGS) -c  $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c $(KERNEL_DIR)/videoMode3/videoMode3.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<


bootlib_min.o: $(KERNEL_DIR)/bootlib_min.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uart_ring.o: $(KERNEL_DIR)/uart_ring.c $(KERNEL_DIR)/uart_ring.h $(KERNEL_DIR)/defines.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

un_minimal_avr.o: ../network/v4/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

# Keep the FAT/SPI-RAM bridge out of LTO.  It calls resident Bootloader5
# assembly entry points and cycle-specific SPI-RAM assembly routines; keeping
# the ordinary AVR ABI here also makes cold-load behavior match the last known
# good asset loader.
bootfs.o: ../bootfs.c ../bootfs.h ../bundle.h $(KERNEL_DIR)/bootlib_min.h $(if $(filter 1,$(COPROC)),../data/coproc_audio.inc ../data/bl6_loading.inc,$(if $(filter 1,$(ADPCM)),../data/adpcm4_music.inc,))
	$(CC) $(INCLUDES) $(filter-out -flto,$(CFLAGS)) -c  $<

soundMixerCoproc.o: ../scanlineMixer/soundMixerCoproc.s ../scanlineMixer/generated/spiram_adpcm4_music_lut.inc
	$(CC) $(INCLUDES) -I".." -I"../scanlineMixer" $(ASMFLAGS) -c $< -o $@

coproc_link.o: ../coproc/coproc_link.c ../coproc/coproc_link.h ../coproc/uzenet_coproc.h ../data/coproc_audio.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

coproc_voice.o: ../coproc/coproc_voice.c ../coproc/coproc_voice.h ../coproc/coproc_link.h ../coproc/un_voice_core.h ../coproc/uzemic_protocol.h ../scanlineMixer/coprocMixer.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

coproc_chat.o: ../coproc/coproc_chat.c ../coproc/coproc_chat.h ../coproc/coproc_link.h ../kernel/defines.h ../kernel/spiram.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

coproc_audio.o: ../coproc/coproc_audio.c ../coproc/coproc_link.h ../coproc/coproc_voice.h ../coproc/mb_bot_vm_abi.h ../data/coproc_audio.inc ../scanlineMixer/coprocMixer.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

musicstream.o: ../musicstream.c ../musicstream.h ../data/music_stream.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

previewstream.o: ../previewstream.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

../data/MUSIC.DAT: ../data/STAGE.DAT ../tools/build_music.py $(wildcard ../data/music/sequences/*.DAT)
	python3 ../tools/build_music.py --stage ../data/STAGE.DAT --output ../data/MUSIC.DAT --header ../data/music_stream.inc

../data/music_stream.inc: ../data/MUSIC.DAT
	@test -f $@ || python3 ../tools/build_music.py --stage ../data/STAGE.DAT --output ../data/MUSIC.DAT --header ../data/music_stream.inc

MUSIC.DAT: ../data/MUSIC.DAT
	cp $< $@

ADPCM_MUSIC_SOURCES = ../data/music/title.flac ../data/music/prebattle.flac ../data/music/ready.flac ../data/music/battle0.flac ../data/music/battle0-critical.flac ../data/music/battle1.flac ../data/music/battle1-critical.flac ../data/music/draw.flac ../data/music/trophy.flac ../data/music/winner.flac ../data/music/pause.flac
ADPCM_SFX_SOURCES = ../data/sfx/bell.wav ../data/sfx/pickup.wav ../data/sfx/explode1.wav ../data/sfx/explode2.wav ../data/sfx/explode3.wav ../data/sfx/bounce.wav ../data/sfx/kick.wav ../data/sfx/plant.wav ../data/sfx/pause.wav ../data/sfx/select.wav ../data/sfx/back.wav ../data/sfx/cursor.wav ../data/sfx/teleport.wav ../data/sfx/teleport2.wav ../data/sfx/sb5-81.wav ../data/sfx/cartmove.wav ../data/sfx/cartstop.wav ../data/sfx/jump.wav ../data/sfx/applause.wav
ADPCM_VOICE_SOURCES = ../data/voice/stuckvoice.wav ../data/voice/hurryupvoice.wav ../data/voice/drawgamevoice.wav ../data/voice/deathvoice.wav ../data/voice/throwvoice.wav

ADPCM4_GENERATOR_DEPS = ../tools/build_adpcm4_music.py ../tools/adpcm_assets.py ../tools/adpcm_codec.py $(ADPCM_MUSIC_SOURCES) $(ADPCM_SFX_SOURCES) $(ADPCM_VOICE_SOURCES)
ADPCM4_BUILD_CMD = python3 ../tools/build_adpcm4_music.py --data-dir ../data/music --sfx-dir ../data/sfx --voice-dir ../data/voice --output ../data/MB4ADPCM.DAT --header ../data/adpcm4_music.inc

../data/MB4ADPCM.DAT: $(ADPCM4_GENERATOR_DEPS)
	$(ADPCM4_BUILD_CMD)

../data/adpcm4_music.inc: ../data/MB4ADPCM.DAT
	@test -f $@ || $(ADPCM4_BUILD_CMD)

MB4ADPCM.DAT: ../data/MB4ADPCM.DAT
	cp $< $@

validate-adpcm4: ../data/MB4ADPCM.DAT $(ADPCM4_LUTS)
	python3 ../tools/test_moving_blast_cleanup.py
	python3 ../tools/validate_adpcm4_release.py
	python3 ../tools/test_adpcm4_seek_timing.py
	python3 ../tools/validate_pass272_simple_cache_errors.py
	python3 ../tools/validate_uart_buffers.py
	python3 ../tools/validate_pass278_preview_fade_magnet_bomb.py
	python3 ../tools/validate_pass279_map1_timer_trophy.py
	python3 ../tools/validate_pass280_speed_ghost_ai_fire.py
	python3 ../tools/validate_pass281_sandman_fungus_strangeloop.py
	python3 ../tools/validate_pass283_preview28_grass_render.py
	python3 ../tools/validate_pass284_nonstop_turn_and_render.py
	python3 ../tools/validate_pass290_intermediate_map_metadata.py
	python3 ../tools/validate_pass291_intro_loader.py
	python3 ../tools/validate_pass292_mode1_base.py
	python3 ../tools/validate_pass293_small_trophy.py
	python3 ../tools/validate_pass294_match_ceremony.py
	python3 ../tools/validate_pass295_match_audio_loop.py
	python3 ../tools/validate_pass296_match_flash_compaction.py
	python3 ../tools/validate_pass297_child_uzenet_trim.py
	python3 ../tools/validate_pass298_setup_spiram.py
	python3 ../tools/validate_pass300_wait_10bit_input.py
	python3 ../tools/validate_pass302_bot_bounds_shared_base.py
	python3 ../tools/validate_pass304_sandman_flash_portals.py
	python3 ../tools/validate_pass305_portal_vsync_separation.py
	python3 ../tools/validate_pass306_setup_slot_resolution.py
	python3 ../tools/validate_pass307_incremental_base_loader.py
	python3 ../tools/validate_pass309_single_base_compact_loader.py
	python3 ../tools/validate_pass311_mode1_runtime_raster.py
	python3 ../tools/validate_pass312_loading_mode1_test.py
	python3 ../tools/validate_pass317_loading_test_dac.py
	python3 ../tools/validate_pass318_mode1_entry_timing.py
	python3 ../tools/validate_pass324_fast_loader_title_audio.py
	python3 ../tools/validate_pass325_intro_external_music.py
	python3 ../tools/validate_pass326_visible_arena_setup_title_select.py
	python3 ../tools/validate_pass327_vsync_fast_spi.py
	python3 ../tools/validate_pass328_loading_intro_anim.py
	python3 ../tools/validate_pass330_prng_sprite_loader.py
	python3 ../tools/validate_pass331_arena_zero_edge_clip.py
	python3 ../tools/validate_pass332_validator_rollforward.py
	python3 ../tools/validate_pass333_preview_ring_trophy.py
	python3 ../tools/validate_pass334_match_trophy_loop.py
	python3 ../tools/validate_pass335_loader_duty_cycle.py
	python3 ../tools/validate_pass336_ring_arena_zero_y.py
	python3 ../tools/validate_pass337_victory_flight_layout.py
	python3 ../tools/validate_pass338_trophy_rom_compaction.py
	python3 ../tools/validate_pass339_softblock_template_inline.py
	python3 ../tools/validate_pass340_bot_service_outline.py
	python3 ../tools/validate_pass341_ghost_edges_trophy_spin.py
	python3 ../tools/validate_pass342_manual_sprite_schedule.py
	python3 ../tools/validate_pass343_sprite_budget_trim.py
	python3 ../tools/validate_pass344_trusted_child_handoff.py
	python3 ../tools/validate_pass345_trusted_bundle_cursor.py
	python3 ../tools/validate_pass346_ninja_house.py
	python3 ../tools/validate_pass347_foreground_efficiency.py
	python3 ../tools/validate_pass348_igloo_foreground_priority.py
	python3 ../tools/validate_pass349_spi_expanded_font.py
	python3 ../tools/validate_pass350_map9_foreground.py
	python3 ../tools/validate_pass351_igloo_bot_decl.py
	python3 ../tools/validate_pass352_map9_spriteoffset_build.py
	python3 ../tools/validate_pass353_ninja_stale_tree_cleanup.py
	python3 ../tools/validate_stage_layout_fixes.py
	python3 ../tools/validate_pass354_stale_south_pole_source.py
	python3 ../tools/validate_pass357_no_blank_gui_transitions.py
	python3 ../tools/validate_pass358_arena_gimmick_y_grass_punch.py
	python3 ../tools/validate_pass359_swirly_southpole_vram_restore.py
	python3 ../tools/validate_pass360_magnetron_restore_barrier.py
	python3 ../tools/validate_pass361_cliff_punch_baseline.py
	python3 ../tools/validate_pass356_conveyor_shift.py
	python3 ../tools/validate_pass355_factory_floor_y.py
	python3 ../tools/validate_pass315_loader_cleanup.py
	python3 ../tools/validate_pass287_grass_punch_fall.py
	python3 ../tools/validate_pass288_timer_row_budget.py
	python3 ../tools/validate_pass286_nonstop_tunnels.py
	python3 ../tools/validate_pass285_nonstop_softblock_push.py

analyze-adpcm4-levels:
	python3 ../tools/analyze_adpcm4_levels.py

../data/TROPHY.DAT: ../data/graphics/gui/trophy-small.png ../data/graphics/gui/titlelogo.png ../data/graphics/sprites.png ../tools/build_trophy.py
	python3 ../tools/build_trophy.py ../data/graphics/gui/trophy-small.png ../data/graphics/gui/titlelogo.png ../data/graphics/sprites.png $@

TROPHY.DAT: ../data/TROPHY.DAT
	cp $< $@

../data/SETUP.DAT: ../tools/build_setup_template.py ../data/graphics/font.png
	python3 ../tools/build_setup_template.py $@

SETUP.DAT: ../data/SETUP.DAT
	cp $< $@

# preview5 is the one hand-authored exception above the conservative 26-art-tile
# budget: SANDMAN needs only five distinct stage-name glyph tiles, so its
# 30 art tiles still fit in the 36 Mode-3 RAM tiles.
PREVIEW5.DAT: ../data/previews/preview5.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --max-tiles 31 --slot-size 2560

PREVIEW%.DAT: ../data/previews/preview%.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV10.DAT: ../data/previews/preview10.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV11.DAT: ../data/previews/preview11.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV12.DAT: ../data/previews/preview12.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV13.DAT: ../data/previews/preview13.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV14.DAT: ../data/previews/preview14.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV15.DAT: ../data/previews/preview15.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV16.DAT: ../data/previews/preview16.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV17.DAT: ../data/previews/preview17.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV18.DAT: ../data/previews/preview18.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV19.DAT: ../data/previews/preview19.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV20.DAT: ../data/previews/preview20.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV21.DAT: ../data/previews/preview21.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV22.DAT: ../data/previews/preview22.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV23.DAT: ../data/previews/preview23.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV24.DAT: ../data/previews/preview24.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV25.DAT: ../data/previews/preview25.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV26.DAT: ../data/previews/preview26.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV27.DAT: ../data/previews/preview27.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560

PREV28.DAT: ../data/previews/preview28.png ../tools/build_preview.py
	python3 ../tools/build_preview.py $< $@ --ram-tiles $(RAM_TILES_COUNT) --slot-size 2560



## PNG-backed graphics sources. All pixel-data .inc files used by the game are
## generated from these files; structural map/frame .inc files remain hand data.
GRAPHICS_STAMP = ../data/graphics/.generated.stamp
GRAPHICS_SOURCE_PNGS = \
	../data/graphics/sprites.png \
	../data/graphics/block.png \
	../data/graphics/palettes.png \
	../data/graphics/powerups.png \
	../data/graphics/font.png \
	../data/graphics/gui/guitiles.png \
	../data/graphics/gui/trophy-small.png \
	../data/graphics/gui/titlelogo.png \
	../data/graphics/map0/leveltiles.png \
	../data/graphics/map1/leveltiles.png \
	../data/graphics/map2/leveltiles.png ../data/graphics/map2/igloo_bg.png ../data/graphics/map2/igloo_fg.png \
	../data/graphics/map3/leveltiles.png \
	../data/graphics/map4/leveltiles.png ../data/graphics/map4/specialsprites.png ../data/graphics/map4/minecart_corner_tl.png \
	../data/graphics/map5/leveltiles.png ../data/graphics/map5/sandman.png \
	../data/graphics/map6/leveltiles.png ../data/graphics/map6/seesaw.png \
	../data/graphics/map7/leveltiles.png ../data/graphics/map7/specialsprites.png \
	../data/graphics/map8/leveltiles.png \
	../data/graphics/map9/leveltiles.png ../data/graphics/map9/foreground.png \
	../data/graphics/map10/leveltiles.png ../data/graphics/map10/seesaw.png \
	../data/graphics/map11/leveltiles.png \
	../data/graphics/map12/leveltiles.png \
	../data/graphics/map13/leveltiles.png \
	../data/graphics/map14/leveltiles.png \
	../data/graphics/map15/leveltiles.png ../data/graphics/map15/grass_source.png ../data/graphics/map15/base_layout.png \
	../data/graphics/map16/leveltiles.png \
	../data/graphics/map17/leveltiles.png ../data/graphics/map18/leveltiles.png ../data/graphics/map19/leveltiles.png \
	../data/graphics/map20/leveltiles.png \
	../data/graphics/map21/leveltiles.png \
	../data/graphics/map22/leveltiles.png \
	../data/graphics/map23/leveltiles.png \
	../data/graphics/map24/leveltiles.png \
	../data/graphics/map25/leveltiles.png \
	../data/graphics/map26/leveltiles.png \
	../data/graphics/map27/leveltiles.png ../data/graphics/map27/igloo_bg.png ../data/graphics/map27/foreground.png \
	../data/graphics/map28/leveltiles.png

$(GRAPHICS_STAMP): ../tools/rebuild_graphics.py ../tools/rebuild_extra_maps.py ../tools/rebuild_mystery_cart.py ../tools/rebuild_decked_out.py ../tools/strip_gameplay_timer_tiles.py ../tools/rebuild_sprites.py ../tools/optimize_map0_sprites.py ../data/graphics/graphics_manifest.json $(GRAPHICS_SOURCE_PNGS)
	python3 ../tools/rebuild_graphics.py
	python3 ../tools/rebuild_extra_maps.py
	python3 ../tools/rebuild_mystery_cart.py
	python3 ../tools/rebuild_decked_out.py
	python3 ../tools/strip_gameplay_timer_tiles.py
	python3 ../tools/rebuild_sprites.py
	python3 ../tools/optimize_map0_sprites.py
	touch $@

## Compile game sources
main.o: ../main.c $(GRAPHICS_STAMP) $(if $(filter 1,$(COPROC)),../data/coproc_audio.inc ../adpcm_song_ids.h ../adpcm_cache_ids.h ../adpcm_sfx_ids.h ../adpcm_voice_ids.h,$(if $(filter 1,$(ADPCM)),../data/adpcm4_music.inc ../adpcm_song_ids.h ../adpcm_cache_ids.h ../adpcm_sfx_ids.h ../adpcm_voice_ids.h,../data/music_stream.inc))
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

##Link
# Cycle-counted assembly objects; the link refuses to run if any of them could
# be relaxed by -mrelax (see ASMFLAGS and tools/verify_asm_norelax.py).
ASM_OBJECTS = $(filter uzeboxVideoEngineCore.o bootlib_min.o spiram.o uzeboxSoundEngineCore.o soundMixerSpiRamAdpcm4.o,$(OBJECTS))
$(TARGET): $(OBJECTS)
	@python3 ../tools/verify_asm_norelax.py $(ASM_OBJECTS)
	 $(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	$(AVR_OBJCOPY) -O ihex $(HEX_FLASH_FLAGS)  $< $@

%.lss: $(TARGET)
	$(AVR_OBJDUMP) -h -S $< > $@

$(UZE_TARGET): $(TARGET) MegaBomber.hex $(INFO)
	python3 ../tools/verify_elf_budget.py $(TARGET)
	$(UZEBIN_DIR)packrom MegaBomber.hex $@ $(INFO)
	python3 ../tools/verify_map_uze_size.py $@

# Apples-to-apples linked backend footprint measurement.  Every variant uses the
# same MAP, release flags, and LTO policy; only the audio backend changes.  ELFs
# are linked directly so an over-budget backend can still be measured.
backend-size:
	@rm -f MegaBomber.midi.elf MegaBomber.adpcm4.elf
	$(MAKE) MAP=$(MAP) ADPCM=0 ADPCM4=0 NO_AI=0 clean-map
	$(MAKE) MAP=$(MAP) ADPCM=0 ADPCM4=0 NO_AI=0 $(TARGET)
	cp $(TARGET) MegaBomber.midi.elf
	$(MAKE) MAP=$(MAP) ADPCM=1 NO_AI=0 clean-map
	$(MAKE) MAP=$(MAP) ADPCM=1 NO_AI=0 $(TARGET)
	cp $(TARGET) MegaBomber.adpcm4.elf
	python3 ../tools/compare_backend_size.py --map $(MAP) MegaBomber.midi.elf MegaBomber.adpcm4.elf
	@rm -f MegaBomber.midi.elf MegaBomber.adpcm4.elf
	$(MAKE) MAP=$(MAP) ADPCM=0 ADPCM4=0 NO_AI=0 clean-map

# backend-size measurements intentionally keep UART/UzeNet enabled for all backends.
# MAP0 carries the front end and MAP4 is currently the tightest observed ADPCM4
# child.  This convenience target measures both without changing release files.
backend-size-critical:
	$(MAKE) MAP=0 backend-size
	$(MAKE) MAP=4 backend-size

# Exact linked AI footprint measurement.  This intentionally builds the same MAP0
# configuration twice, changing only MB_DISABLE_AI.  It links ELFs directly so
# the normal 60 KiB packrom guard does not prevent measurement of an over-budget
# release candidate.  The no-AI build also omits AI-only SRAM arrays.
.PHONY: ai-size ai-size-adpcm4
ai-size:
	@rm -f MegaBomber.ai-on.elf MegaBomber.ai-off.elf
	$(MAKE) MAP=0 ADPCM=$(ADPCM) ADPCM4=$(ADPCM4) NO_AI=0 clean-map
	$(MAKE) MAP=0 ADPCM=$(ADPCM) ADPCM4=$(ADPCM4) NO_AI=0 $(TARGET)
	cp $(TARGET) MegaBomber.ai-on.elf
	$(MAKE) MAP=0 ADPCM=$(ADPCM) ADPCM4=$(ADPCM4) NO_AI=1 clean-map
	$(MAKE) MAP=0 ADPCM=$(ADPCM) ADPCM4=$(ADPCM4) NO_AI=1 $(TARGET)
	cp $(TARGET) MegaBomber.ai-off.elf
	python3 ../tools/compare_ai_size.py MegaBomber.ai-on.elf MegaBomber.ai-off.elf
	@rm -f MegaBomber.ai-on.elf MegaBomber.ai-off.elf
	$(MAKE) MAP=0 ADPCM=$(ADPCM) ADPCM4=$(ADPCM4) NO_AI=0 clean-map

# Convenience target matching release-adpcm4's MAP0 compiler/audio configuration.
ai-size-adpcm4:
	$(MAKE) ADPCM=1 ai-size

size: ${TARGET}
	@echo
	@$(AVR_SIZE) ${TARGET}

## Clean targets
# clean-build is intentionally map-neutral and preserves generated release files.
clean-build:
	-rm -rf $(OBJECTS) uart_ring.o MegaBomber.elf MegaBomber.midi.elf MegaBomber.adpcm4.elf MegaBomber.ai-on.elf MegaBomber.ai-off.elf dep/* MegaBomber.hex MegaBomber.lss MegaBomber.map $(LEGACY_LOADER_ARTIFACTS)

# Used internally when switching the compile-time MAP value.
clean-map: clean-build
	-rm -f $(UZE_TARGET)

# Full clean removes intermediates and the self-contained release.
clean: clean-build
	-rm -rf MUSIC.DAT TROPHY.DAT SETUP.DAT $(PREVIEW_DATS) preview*.png $(GRAPHICS_STAMP) $(ALL_MAP_UZES) $(LEGACY_MAP_UZES) mbrmap0.uze mbrmap0_patch.uze mbintro_patch.uze mb4intro_patch.uze MBINTRO.UZE MB4INTRO.UZE MGBMIDI.DAT MGABMBER.UZE MB4ADPCM.DAT MGB4ADPC.DAT MGABMB4X.UZE $(LEGACY_LOADER_ARTIFACTS)
	-find . -maxdepth 1 -type f \( -name '[[]MB4MAP*.UZE]' -o -name '[[]MBRMAP*.UZE]' \) -delete
	$(MAKE) -f Makefile.intro clean


## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
