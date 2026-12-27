###############################################################################
# Astrostack dual-ROM build
#
#   make        -> ASTROSTACK.uze + ASTROEX.uze + ASTROEX.DAT
#   make base   -> normal Uzebox MIDI + patch-SFX ROM
#   make ex     -> SD/SPI-RAM sampled-audio EX ROM
#
# EX uses a scanline SPI-RAM mixer derived from the earlier direct-PCM work.
# TOR intro/menu cues plus title.raw, resources/play0.raw, resources/play1.raw,
# and score.raw are converted by dconvert to full-rate 2-bit precedent-scaling
# ADPCM. There is no 524-byte PCM mix buffer: the persistent compressed queue
# is exactly two music bytes plus two SFX bytes. Stock Mode 3 keeps its normal
# restore list in SRAM.
###############################################################################

.DEFAULT_GOAL := all
.NOTPARALLEL:

MCU = atmega644
CC = avr-gcc
PYTHON ?= python3
UZEBOX_ROOT ?= $(if $(wildcard ../../../kernel),../../..,$(if $(wildcard ../../../../uzebox-master/kernel),../../../../uzebox-master,$(HOME)/dev/uzebox-master))
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
ASTRO_ROM_BUILD ?= 2026122701

AUDIO_TEST ?= 0

ifeq ($(VARIANT),)

.PHONY: all base ex clean size validate
all: base ex

base:
	$(MAKE) VARIANT=BASE build

ex:
	$(MAKE) VARIANT=EX build

size:
	$(MAKE) VARIANT=BASE size
	$(MAKE) VARIANT=EX size

validate:
	python3 ../tools/validate_layout.py --width 32 --height 26 ../ASTROSTACK.c
	python3 ../tools/validate_audio_patches.py ../data/patches.inc --header ../AstroPile.h
	python3 ../tools/validate_ai.py ../ASTROSTACK.c ../AstroPile.h
	python3 ../tools/validate_runtime_playability.py ../ASTROSTACK.c ../AstroPile.h
	python3 ../tools/validate_random_hud.py ../ASTROSTACK.c ../AstroPile.h Makefile ../data
	python3 ../tools/validate_ram_tile_budget.py ../ASTROSTACK.c ../AstroPile.h Makefile
	python3 ../tools/validate_attack_2p.py ../ASTROSTACK.c ../AstroPile.h
	python3 ../tools/validate_dual_audio.py ..
	python3 ../tools/validate_scanline_audio.py ..

clean:
	-rm -rf _obj_/BASE _obj_/EX dep generated_ex ../data/generated_pcm
	-rm -f network_sound.s astro_net_compat.h .astro-net-stamp
	-rm -f ASTROSTACK.elf ASTROSTACK.hex ASTROSTACK.eep ASTROSTACK.lss ASTROSTACK.map ASTROSTACK.uze
	-rm -f ASTROEX.elf ASTROEX.hex ASTROEX.eep ASTROEX.lss ASTROEX.map ASTROEX.uze ASTROEX.DAT

else

ifeq ($(VARIANT),BASE)
GAME = ASTROSTACK
INFO = ../gameinfo.properties
ASTROSTACK_BUILD_EX = 0
else ifeq ($(VARIANT),EX)
GAME = ASTROEX
INFO = ../gameinfo-ex.properties
ASTROSTACK_BUILD_EX = 1
else
$(error VARIANT must be BASE or EX)
endif

TARGET = $(GAME).elf
OBJDIR = _obj_/$(VARIANT)

COMMON = -mmcu=$(MCU)
KERNEL_OPTIONS  = -DVIDEO_MODE=3 -DINTRO_LOGO=0
KERNEL_OPTIONS += -DRESOLUTION_EXT=1 -DVRAM_TILES_H=32
KERNEL_OPTIONS += -DTRUE_RANDOM_GEN=1
KERNEL_OPTIONS += -DTRANSLUCENT_COLOR=0x95
KERNEL_OPTIONS += -DSCREEN_TILES_V=26 -DFIRST_RENDER_LINE=28
KERNEL_OPTIONS += -DASTROSTACK_BUILD_EX=$(ASTROSTACK_BUILD_EX)

ifeq ($(VARIANT),BASE)
KERNEL_OPTIONS += -DRAM_TILES_COUNT=16 -DMAX_SPRITES=8
# Traditional Uzebox music engine and channel-5 patch effects.
MIX_PATH := $(realpath ../data/sounds.inc)
EMPTY :=
SPACE := $(EMPTY) $(EMPTY)
SPACE_ESC := \\$(SPACE)
MIX_PATH_ESC := $(subst $(SPACE),$(SPACE_ESC),$(MIX_PATH))
KERNEL_OPTIONS += -DSOUND_MIXER=1 -DMUSIC_ENGINE=MIDI
KERNEL_OPTIONS += -DSOUND_CHANNEL_5_ENABLE=1 -DNO_CHAN_EXPRESSION=0
KERNEL_OPTIONS += -DASTROSTACK_ENABLE_AUDIO=1
KERNEL_OPTIONS += -DMIXER_WAVES=\"$(MIX_PATH_ESC)\"
ifeq ($(AUDIO_TEST),1)
KERNEL_OPTIONS += -DASTROSTACK_AUDIO_DIAGNOSTICS=1
endif
else
# EX supplies process_music/update_sound itself through the kernel custom-mixer ABI.
# The custom mixer defaults to NO_CHANNELS=1 in the patched kernel defines.h, so
# no stock channel/mixer state is allocated.  These cycle counts are the actual
# fixed normal-HSync cost and the worst pre/post-EQ cost of soundMixerSpiRamAdpcm.s.
# No MIDI track/channel state or patch table is linked into this ROM. Astrostack's only live hardware
# sprites are the six 8x8 particles. Their X coordinate remains tile-aligned;
# only Y drifts by pixels, so each particle can intersect at most two tile cells.
# Worst-case compositor demand is therefore 6*2 = 12 RAM tiles. Reserve 16 for
# four tiles of margin. BASE uses the same proven compositor budget.
KERNEL_OPTIONS += -DRAM_TILES_COUNT=16 -DMAX_SPRITES=8
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_CUSTOM -DMUSIC_ENGINE=STREAM -DENABLE_MIXER=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=224 -DAUDIO_OUT_VSYNC_CYCLES=82
endif

KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16
KERNEL_OPTIONS += -DASTRO_ROM_BUILD=$(ASTRO_ROM_BUILD)UL

CFLAGS = $(COMMON) -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os
CFLAGS += -fsigned-char -ffunction-sections -fno-toplevel-reorder
CFLAGS += -fdata-sections -ffreestanding -fomit-frame-pointer -fmerge-all-constants
CFLAGS += -MMD -MP $(KERNEL_OPTIONS)
ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
INCLUDES = -I"$(KERNEL_DIR)" -I".." -I"../network" -I"."
EX_DEFINES =
NET_GENERATED = network_sound.s astro_net_compat.h

LDFLAGS = $(COMMON) -Wl,-Map=$(GAME).map -Wl,-gc-sections
HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

COMMON_OBJECTS = $(OBJDIR)/uzeboxVideoEngineCore.o
COMMON_OBJECTS += $(OBJDIR)/uzeboxCore.o
COMMON_OBJECTS += $(OBJDIR)/astro_net.o $(OBJDIR)/un_minimal_avr.o
COMMON_OBJECTS += $(OBJDIR)/ASTROSTACK.o

ifeq ($(VARIANT),BASE)
OBJECTS = $(COMMON_OBJECTS)
OBJECTS += $(OBJDIR)/uzeboxVideoEngine.o
OBJECTS += $(OBJDIR)/uzeboxSoundEngine.o $(OBJDIR)/uzeboxSoundEngineCore.o
RESOURCES =
else
OBJECTS = $(COMMON_OBJECTS)
OBJECTS += $(OBJDIR)/uzeboxVideoEngine.o
OBJECTS += $(OBJDIR)/soundMixerSpiRamAdpcm.o
OBJECTS += $(OBJDIR)/bootlib.o $(OBJDIR)/spiram.o
OBJECTS += $(OBJDIR)/astro_ex_audio.o
RESOURCES = ASTROEX.DAT
endif

ifeq ($(VARIANT),EX)
$(OBJECTS): | $(EX_DEFINES)
endif

.PHONY: build size preflight validate
build: preflight validate $(NET_GENERATED) $(RESOURCES) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

validate:
	python3 ../tools/validate_layout.py --width 32 --height 26 ../ASTROSTACK.c
	python3 ../tools/validate_audio_patches.py ../data/patches.inc --header ../AstroPile.h
	python3 ../tools/validate_ai.py ../ASTROSTACK.c ../AstroPile.h
	python3 ../tools/validate_runtime_playability.py ../ASTROSTACK.c ../AstroPile.h
	python3 ../tools/validate_random_hud.py ../ASTROSTACK.c ../AstroPile.h Makefile ../data
	python3 ../tools/validate_ram_tile_budget.py ../ASTROSTACK.c ../AstroPile.h Makefile
	python3 ../tools/validate_attack_2p.py ../ASTROSTACK.c ../AstroPile.h
	python3 ../tools/validate_dual_audio.py ..
	python3 ../tools/validate_scanline_audio.py ..

preflight:
	@command -v $(CC) >/dev/null 2>&1 || { echo "ERROR: avr-gcc not found in PATH"; exit 1; }
	@command -v avr-objcopy >/dev/null 2>&1 || { echo "ERROR: avr-objcopy not found in PATH"; exit 1; }
	@command -v avr-objdump >/dev/null 2>&1 || { echo "ERROR: avr-objdump not found in PATH"; exit 1; }
	@command -v avr-size >/dev/null 2>&1 || { echo "ERROR: avr-size not found in PATH"; exit 1; }
	@test -f "$(KERNEL_DIR)/uzeboxCore.c" || { echo "ERROR: Uzebox kernel not found at $(KERNEL_DIR)"; exit 1; }
	@test -x "$(UZEBIN_DIR)/packrom" || { echo "ERROR: packrom not found at $(UZEBIN_DIR)/packrom"; exit 1; }
ifeq ($(VARIANT),EX)
	@test -x "$(UZEBIN_DIR)/dconvert" || { echo "ERROR: dconvert not found at $(UZEBIN_DIR)/dconvert"; exit 1; }
endif

$(OBJDIR):
	mkdir -p $@

PADDED_PCM_STAMP = ../data/generated_pcm/.stamp

$(PADDED_PCM_STAMP): ../data/pcm/intro.raw ../data/pcm/title.raw ../resources/play0.raw ../resources/play1.raw ../data/pcm/score.raw ../data/pcm/menu-click.raw ../data/pcm/menu-blip.raw ../tools/prepare_ex_pcm.py
	python3 ../tools/prepare_ex_pcm.py --project ..

ASTROEX.DAT: $(PADDED_PCM_STAMP) ../data/eof-dummy.inc ../data/sd-resource-gen.cfg ../tools/init_ex_dat.py ../tools/validate_ex_dat_file.py
	-rm -f $@
	# dconvert's -1 offset means append after an existing output file.
	# Reserve sector 0 for its resource directory before appending audio.
	python3 ../tools/init_ex_dat.py $@
	$(UZEBIN_DIR)/dconvert ../data/sd-resource-gen.cfg
	python3 ../tools/validate_ex_dat_file.py $@ --intro-bytes 15224 --title-bytes 114628 --play0-bytes 106210 --play1-bytes 123936 --score-bytes 3378 --menu-click-bytes 162 --menu-blip-bytes 470

$(OBJDIR)/uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(OBJDIR)/uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(OBJDIR)/uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

.astro-net-stamp: ../tools/build_uzenet.py ../ASTROSTACK.c ../AstroPile.h ../network/astro_net.c ../network/astro_net.h ../network/un_minimal_avr.S ../network/un_minimal.h ../network/un_wire.h ../network/un_cancel.h ../network/uzenet_rom_identity.h
	$(PYTHON) ../tools/build_uzenet.py --kernel $(KERNEL_DIR) --output .
	@touch $@

network_sound.s astro_net_compat.h: .astro-net-stamp ;

$(OBJDIR)/uzeboxSoundEngineCore.o: network_sound.s | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/astro_net.o: ../network/astro_net.c ../network/astro_net.h astro_net_compat.h ../network/un_minimal.h ../network/un_wire.h ../network/un_cancel.h ../network/uzenet_rom_identity.h | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(OBJDIR)/un_minimal_avr.o: ../network/un_minimal_avr.S | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

../customMixer/generated/spiram_adpcm_lut.inc: ../tools/build_adpcm_lut.py
	python3 ../tools/build_adpcm_lut.py $@

$(OBJDIR)/soundMixerSpiRamAdpcm.o: ../customMixer/soundMixerSpiRamAdpcm.s ../customMixer/generated/spiram_adpcm_lut.inc | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/bootlib.o: $(KERNEL_DIR)/bootlib.s | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/spiram.o: $(KERNEL_DIR)/spiram.s | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/astro_ex_audio.o: ../audioEx/astro_ex_audio.c ../audioEx/astro_ex_audio.h | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(OBJDIR)/ASTROSTACK.o: ../ASTROSTACK.c ../AstroPile.h ../network/astro_net.h ../data/inc/da-logo-f0.inc ../data/inc/da-logo-f1.inc ../data/inc/da-logo-f2.inc ../data/inc/da-logo-f3.inc ../data/inc/da-logo-f4.inc ../data/inc/da-logo-f5.inc ../data/inc/da-logo-f6.inc | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: %.hex $(INFO)
	$(UZEBIN_DIR)/packrom $< $@ $(INFO)
ifeq ($(VARIANT),EX)
	$(PYTHON) ../tools/bundle_uzfiles1.py --uze $@ --dat ASTROEX.DAT
endif

size: $(TARGET)
	@echo
	@echo "$(VARIANT) / $(GAME)"
	@avr-size -C --mcu=$(MCU) $(TARGET)

-include $(wildcard $(OBJDIR)/*.d)

endif
