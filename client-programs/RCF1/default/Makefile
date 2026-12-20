###########################
# R.C. Pro-Am Uzebox port
###########################

PROJECT = RcProAm
GAME = RcProAm
MCU = atmega644
TARGET = $(GAME).elf
AVR_TOOLCHAIN ?= $(firstword $(wildcard $(HOME)/toolchains/avr-gcc-*/bin /opt/avr8-gnu-toolchain-linux_x86_64/bin))
CC = $(if $(AVR_TOOLCHAIN),$(AVR_TOOLCHAIN)/avr-gcc,avr-gcc)
PYTHON ?= python3
ROM_BUILD := $(shell $(PYTHON) ../../../uzenet-uzebox-client/tools/uzenet_rom_metadata.py ../official-rom.json --field build)
INFO = ../gameinfo.properties

# Pass152 keeps the pass151 racetrack/fine-scroll baseline and re-enables
# cycle-neutral ROM/RAM tile switching. A transparent 16x16 test metasprite is
# composited into the existing 24 RAM-tile override pool during VBlank.
RCPROAM_ADPCM4 ?= 1
RCPROAM_BUFFERED_AUDIO ?= 0
RCPROAM_DIAG_240 ?= 1
RCPROAM_SPI_TILE_DIAG ?= 0
RCPROAM_SPI_FLASH_TILES ?= 1
RCPROAM_LINK ?= 1
RCP_HYPERKIN_INPUT ?= 1
RCP_VM_ASM_BUILDERS ?= 1
RCP_PHYSICS_ASM ?= $(RCP_VM_ASM_BUILDERS)
RCP_SPRITE_OPACITY ?= $(RCP_VM_ASM_BUILDERS)
ifeq ($(RCPROAM_LINK),1)
ifneq ($(RCPROAM_ADPCM4),1)
$(error RCPROAM_LINK=1 requires the fixed-cycle ADPCM UART service; use RCPROAM_LINK=0 for silent diagnostics)
endif
endif

# Standard placement when this directory is copied to uzebox/demos/RcProAm/.
UZEBOX_ROOT ?= ../../../../uzebox-master
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
UZENET_FIRMWARE ?= ../../../custom-firmware
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin/

# VIDEO_MODE=0 is Uzebox's normal custom-video-mode mechanism.  defines.h will
# include ../videoModeRcProAm/videoMode.def.h through -I".." below.
KERNEL_OPTIONS = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=videoModeRcProAm
KERNEL_OPTIONS += -DINTRO_LOGO=0 -DSCROLLING=0 -DCENTER_ADJUSTMENT=0
KERNEL_OPTIONS += -DRCP_HYPERKIN_INPUT=$(RCP_HYPERKIN_INPUT)
KERNEL_OPTIONS += -DRCP_VM_ASM_BUILDERS=$(RCP_VM_ASM_BUILDERS)
KERNEL_OPTIONS += -DRCP_PHYSICS_ASM=$(RCP_PHYSICS_ASM)
KERNEL_OPTIONS += -DRCP_SPRITE_OPACITY=$(RCP_SPRITE_OPACITY)
KERNEL_OPTIONS += -DUN_MINIMAL_BRANCH_GUARDS=1
ifeq ($(RCPROAM_ADPCM4),1)
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DNO_CHANNELS=1
KERNEL_OPTIONS += -DRCPROAM_ADPCM4=1 -DRCPROAM_BUFFERED_AUDIO=0
else
# Silent stock control path. Keep the kernel VSYNC ring buffer and its normal
# HSync timing, but omit the stock channel/music engine completely. This is the
# documented raw-buffer configuration and avoids pulling in SetMixer*/waves/
# steptable while we isolate the video shell.
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC -DNO_CHANNELS=1 -DENABLE_MIXER=0
KERNEL_OPTIONS += -DSOUND_CHANNEL_5_ENABLE=0 -DRCPROAM_ADPCM4=0
KERNEL_OPTIONS += -DRCPROAM_BUFFERED_AUDIO=$(RCPROAM_BUFFERED_AUDIO)
endif
# These three switches disable only the STOCK Uzebox sprite/Mode-3 machinery.
# RAM_TILES_COUNT=0 prevents a second kernel ram_tiles/user_ram_tiles allocation;
# this custom mode still owns RCPROAM_VM_RAM_TILES (36 in the mode header).
KERNEL_OPTIONS += -DMAX_SPRITES=0 -DRAM_TILES_COUNT=0 -DSPRITES_AUTO_PROCESS=0
KERNEL_OPTIONS += -DUART=$(RCPROAM_LINK) -DUART_RX_BUFFER_SIZE=32 -DUART_TX_BUFFER_SIZE=32
# Pass235/236: RAM-tile pool size. Sprite multiplexing (rotating claim order)
# shows more sprites than the pool holds on alternate frames. 32 tiles is one
# 256-byte page less than 36 (33..36 all round up to the same page), which
# the stack needs. Menu screens must fit (tools/frontend_host_test.c).
# Valid: 16..36.
RCPROAM_RAM_TILES ?= 32
KERNEL_OPTIONS += -DRCPROAM_VM_RAM_TILES=$(RCPROAM_RAM_TILES)
# palette page directly after the (page-rounded) RAM tiles; .data after it
RCP_PAL_ADDR  := $(shell printf "0x%X" $$(( 0x800100 + (($(RCPROAM_RAM_TILES)*64+255)/256)*256 )))
RCP_DATA_ADDR := $(shell printf "0x%X" $$(( $(RCP_PAL_ADDR) + 16 )))
KERNEL_OPTIONS += -DNO_EEPROM_FORMAT=1 -DCONTROLLERS_VSYNC_READ=0
# Single-buffer custom RAM-tile pool. User code explicitly calls the custom
# compositor after game/camera state is finalized for the frame.
KERNEL_OPTIONS += -DRCPROAM_DIAG_240=$(RCPROAM_DIAG_240)
KERNEL_OPTIONS += -DRCPROAM_SPI_TILE_DIAG=$(RCPROAM_SPI_TILE_DIAG)
KERNEL_OPTIONS += -DRCPROAM_SPI_FLASH_TILES=$(RCPROAM_SPI_FLASH_TILES)

COMMON = -mmcu=$(MCU)
RCPROAM_LTO ?= 1
ifeq ($(RCPROAM_LTO),1)
COMMON += -flto
endif

CFLAGS = $(COMMON)
CFLAGS += -DRCF1_ROM_BUILD=$(ROM_BUILD)UL
CFLAGS += -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -mcall-prologues
CFLAGS += -fsigned-char -ffunction-sections -fdata-sections -fno-ipa-sra -finline-limit=2
# Dependency files hold absolute header paths, which differ between the
# Windows toolchain (c:\...) and Linux/WSL. Keep one dep directory per host
# so a .d written by one is never parsed by the other ("multiple target
# patterns").
DEPDIR := dep$(if $(filter Windows_NT,$(OS)),-win,)
CFLAGS += -MD -MP -MT $(*F).o -MF $(DEPDIR)/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)
CFLAGS += -DPF_USE_WRITE=0

# Shrink ordinary C calls/pointer code; keep every hand-written raster/audio
# instruction in its original form even when the linker relaxes C calls.
ifeq ($(RCP_SPRITE_OPACITY),1)
# The costly compositor/physics loops have explicit assembly implementations.
# Keep remaining C loops compact; native timing checks cover this profile.
RCP_SIZE_FLAGS ?= -fno-tree-forwprop -fno-inline-functions-called-once -fno-move-loop-invariants -fno-tree-loop-optimize
else
RCP_SIZE_FLAGS ?= -fno-tree-forwprop
endif
CFLAGS += -mrelax -mstrict-X $(RCP_SIZE_FLAGS)
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2 -Wa,-mno-link-relax

# Pass234: keep the frame builders at O2 via per-function attributes; the
# main state machine is Os. LTO applies only to ordinary C units.
# Pass159: frame preparation is CPU-bound while the moving transparent sprite
# is active. Keep the project at -Os, but optimize the hot foreground builders
# for speed; these files are small compared with the 12.5K track tile set.
HOT_CFLAGS = $(filter-out -Os -flto $(RCP_SIZE_FLAGS),$(CFLAGS)) -O2
# The C-only diagnostic renderer needs size optimization as UI code grows.
# Cycle-comparison probes still compile their independent C reference at O2.
VM_CFLAGS = $(HOT_CFLAGS)
ifeq ($(RCP_VM_ASM_BUILDERS),0)
VM_CFLAGS = $(filter-out -O2,$(HOT_CFLAGS)) -Os $(RCP_SIZE_FLAGS) $(if $(filter 1,$(RCPROAM_LTO)),-flto,)
endif

LDFLAGS = $(COMMON)
ifeq ($(RCPROAM_LTO),1)
LDFLAGS += -Os -mcall-prologues
endif
LDFLAGS += -Wl,-Map=$(GAME).map -Wl,-gc-sections -mrelax
LDFLAGS += -Wl,-T,../rcproam_flash_limit.ld
# Pass222: 256-byte aligned SRAM for the assembly compositor. RAM tiles occupy
# 0x0100-0x09FF and the 16-byte car palette starts at 0x0A00; ordinary .data
# (and .bss/.noinit after it) begins right after the palette.
LDFLAGS += -Wl,--section-start=.rcp_aligned=0x800100 -Wl,--section-start=.rcp_palette=$(RCP_PAL_ADDR)
LDFLAGS += -Wl,--section-start=.data=$(RCP_DATA_ADDR)

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

BASE_OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o spiram.o \
               RcProAm.o rcp_input.o rcf1_netplay.o rcp_series.o rcp_link.o rcp_link_uart.o rcp_online.o rcp_online_uart.o rcp_frontend.o rcp_tracks.o rcp_results.o track_assets.o car_frames_compact.o track_surface.o car_physics.o rcp_physics.o rcp_ai.o rcp_contact.o rcp_banner.o rcproam_spimap.o rcproam_spivram_mode.o rcproam_vm_builders.o rcproam_car_blit.o rcproam_sprite.o videoModeRcProAm.o

ifeq ($(RCPROAM_ADPCM4),1)
BASE_OBJECTS += un_minimal_avr.o m18_adpcm_audio.o m18_audio_loader_simple.o m18_bootfs.o diskio.o
# Fused Mode-18 audio: the stock ABI services blank/non-visible HSyncs while
# update_sound_rcproam owns visible lines and pre-arms the VRAM stream.
AUDIO_OBJECTS = soundMixerSpiRamAdpcm4Stock.o soundMixerSpiRamAdpcm4Vram.o \
                soundCompat.o
else
# Hardware-proven silent/video-only control path.
AUDIO_OBJECTS = soundMixerVsyncControl.o
endif

OBJECTS = $(BASE_OBJECTS) $(AUDIO_OBJECTS)

INCLUDES = -I"$(UZENET_FIRMWARE)/client" -I"$(UZENET_FIRMWARE)/include" -I"$(KERNEL_DIR)" -I"$(KERNEL_DIR)/petitfatfs" -I".." -I"../videoModeRcProAm" -I"../scanlineMixer"

all: $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../videoModeRcProAm/videoMode.def.h ../videoModeRcProAm/videoModeCore.s ../videoModeRcProAm/videoModeRcProAmSpiVram.s ../videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s ../videoModeRcProAm/results_raster.inc ../assets/hud_font.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c ../videoModeRcProAm/videoMode.def.h ../videoModeRcProAm/videoMode.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

rcp_online.o: ../rcp_online.c ../rcp_online.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
rcp_input.o: ../rcp_input.c ../rcp_input.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
rcp_online_uart.o: ../rcp_online_uart.c ../rcp_online.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
rcp_frontend.o: ../rcp_frontend.c ../rcp_frontend.h ../assets/gui_bank.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
rcp_tracks.o: ../rcp_tracks.c ../rcp_tracks.h ../assets/track_catalog.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
rcp_series.o: ../rcp_series.c ../rcp_series.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

rcp_results.o: ../rcp_results.c ../rcp_results.h ../assets/results_assets.h ../assets/results_tiles.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

RCP_TEST_FLAGS ?=
RcProAm.o: ../RcProAm.c ../official-rom.json ../rcproam_spivram_mode.h ../videoModeRcProAm/videoMode.h ../assets/track_assets.h ../assets/car_sprites.h ../assets/car_orientations.h ../car_physics.h ../rcp_ai.h ../rcp_contact.h ../rcp_banner.h ../assets/banner_tiles.h ../audio/m18_adpcm_audio.h ../assets/gui_bank.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@ $(RCP_TEST_FLAGS)

track_assets.o: ../assets/track_assets.c ../assets/track_assets.h ../assets/banner_tiles.inc
	$(CC) $(INCLUDES) $(filter-out -flto,$(CFLAGS)) -c $< -o $@

car_sprites.o: ../assets/car_sprites.c ../assets/car_sprites.h
	$(CC) $(INCLUDES) $(filter-out -flto,$(CFLAGS)) -c $< -o $@

track_surface.o: ../assets/track_surface.c ../assets/track_surface.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

rcproam_spimap.o: ../rcproam_spimap.c ../rcproam_spimap.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

# Runs a few times per frame, not per pixel: keep it -Os for flash headroom.
car_physics.o: ../car_physics.c ../car_physics.h ../rcp_physics_layout.h ../assets/track_surface.h ../rcproam_spimap.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

# Opponent drivers/contact. Racing lines load from the SD catalog; do not
# link ai_line.o (LTO otherwise retains its unused PROGMEM array).
rcp_ai.o: ../rcp_ai.c ../rcp_ai.h ../car_physics.h ../assets/ai_line.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

rcp_link.o: ../rcp_link.c ../rcp_link.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

rcp_link_uart.o: ../rcp_link_uart.c ../rcp_link.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

# Pass232: race-start banner (tools/build_banner_tiles.py -> assets/banner_tiles.*)
rcp_banner.o: ../rcp_banner.c ../rcp_banner.h ../assets/banner_tiles.h ../assets/gui_bank.h ../rcproam_spimap.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

rcp_contact.o: ../rcp_contact.c ../rcp_contact.h ../car_physics.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ai_line.o: ../assets/ai_line.c ../assets/ai_line.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

rcproam_car_blit.o: ../rcproam_car_blit.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

car_frames_compact.o: ../assets/car_frames_compact.c ../assets/car_sprites.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

car_sprites_8bpp.o: ../assets/car_sprites_8bpp.c ../assets/car_sprites_8bpp.h ../assets/car_sprites.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

rcproam_spivram_mode.o: ../rcproam_spivram_mode.c ../rcproam_spivram_mode.h
	$(CC) $(INCLUDES) $(VM_CFLAGS) -c $< -o $@

rcproam_vm_builders.o: ../rcproam_vm_builders.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

rcp_physics.o: ../rcp_physics.s ../rcp_physics_layout.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

rcproam_sprite.o: ../rcproam_sprite.s ../assets/sprite_opacity.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

../assets/sprite_opacity.inc: ../RcProAm.c ../assets/car_sprites.c ../assets/car_frames_compact.c ../tools/build_sprite_opacity.py ../tools/analyze_sprite_packing.py
	$(PYTHON) ../tools/build_sprite_opacity.py

videoModeRcProAm.o: ../videoModeRcProAm/videoMode.c ../videoModeRcProAm/videoMode.h ../rcproam_spivram_mode.h
	$(CC) $(INCLUDES) $(HOT_CFLAGS) -c $< -o $@

ifeq ($(RCPROAM_ADPCM4),0)
# Self-contained known-good VSYNC control mixer. Keep this local so the control
# ROM does not depend on any modified sound-core layout in the global kernel.
soundMixerVsyncControl.o: ../scanlineMixer/soundMixerVsyncControl.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
	@avr-nm -g $@ | grep -Eq '[[:space:]]mix_buf$$' || { echo "ERROR: $@ does not define mix_buf"; exit 1; }
	@avr-nm -g $@ | grep -Eq '[[:space:]]mix_pos$$' || { echo "ERROR: $@ does not define mix_pos"; exit 1; }
	@avr-nm -g $@ | grep -Eq '[[:space:]]mix_bank$$' || { echo "ERROR: $@ does not define mix_bank"; exit 1; }
	@avr-nm -g $@ | grep -Eq '[[:space:]]update_sound$$' || { echo "ERROR: $@ does not define update_sound"; exit 1; }
endif

m18_adpcm_audio.o: ../audio/m18_adpcm_audio.c ../audio/m18_adpcm_audio.h ../audio/title_adpcm4.h ../rcproam_spimap.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

m18_audio_loader_simple.o: ../audio/m18_audio_loader_simple.c ../assets/track_map.h ../assets/gui_bank.h ../audio/m18_adpcm_audio.h ../audio/m18_bootfs.h ../audio/title_adpcm4.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

m18_bootfs.o: ../audio/m18_bootfs.c ../audio/m18_bootfs.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

diskio.o: ../audio/m18_diskio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

soundMixerSpiRamAdpcm4Stock.o: ../scanlineMixer/soundMixerSpiRamAdpcm4Stock.s ../scanlineMixer/generated/spiram_adpcm4_music_lut.inc ../scanlineMixer/generated/spiram_adpcm4_aux_lut.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerSpiRamAdpcm4Vram.o: ../scanlineMixer/soundMixerSpiRamAdpcm4Vram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundCompat.o: ../audio/soundCompat.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

RCP_ASM_OBJECTS = un_minimal_avr.o  $(filter uzeboxVideoEngineCore.o spiram.o rcproam_car_blit.o rcproam_vm_builders.o rcproam_sprite.o rcp_physics.o soundMixerSpiRamAdpcm4Stock.o soundMixerSpiRamAdpcm4Vram.o soundCompat.o soundMixerVsyncControl.o,$(OBJECTS))
$(TARGET): $(OBJECTS) ../rcproam_flash_limit.ld ../tools/verify_asm_norelax.py
	$(PYTHON) ../tools/verify_asm_norelax.py $(RCP_ASM_OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

ifeq ($(RCPROAM_ADPCM4),1)
$(GAME).base.uze: $(GAME).hex
	$(UZEBIN_DIR)packrom $(GAME).hex $@ $(INFO)

$(GAME).uze: $(GAME).base.uze ../audio/title.ad4 ../assets/gui_bank.bin ../assets/track_catalog.bin ../assets/results_bank.bin ../tools/append_m18_audio.py
	$(PYTHON) ../tools/append_m18_audio.py --uze $(GAME).base.uze --audio ../audio/title.ad4 --map ../assets/gui_bank.bin ../assets/track_catalog.bin ../assets/results_bank.bin --output $@
else
$(GAME).uze: $(GAME).hex
	$(UZEBIN_DIR)packrom $(GAME).hex $@ $(INFO)
endif

# Always use avr-libc's MCU-aware summary so Linux/WSL builds print the
# traditional Uzebox memory report (Program/Data bytes and percentages).
size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET) 2>/dev/null || avr-size $(TARGET)
	@echo "NOTE: Data above excludes the page-aligned compositor SRAM below (add it):"
	@avr-size -A $(TARGET) | grep -E '^\.rcp_(aligned|palette)'

adpcm4:
	$(MAKE) clean
	$(MAKE) RCPROAM_ADPCM4=1 RCPROAM_BUFFERED_AUDIO=0 all

stock-audio:
	$(MAKE) clean
	$(MAKE) RCPROAM_ADPCM4=0 RCPROAM_LINK=0 RCPROAM_BUFFERED_AUDIO=0 all

video-only:
	$(MAKE) clean
	$(MAKE) RCPROAM_ADPCM4=0 RCPROAM_LINK=0 RCPROAM_BUFFERED_AUDIO=0 all

control128:
	$(MAKE) clean
	$(MAKE) RCPROAM_ADPCM4=0 RCPROAM_LINK=0 RCPROAM_BUFFERED_AUDIO=0 RCPROAM_SPI_FLASH_TILES=0 RCPROAM_SPI_TILE_DIAG=0 RCPROAM_DIAG_240=0 all

control240:
	$(MAKE) clean
	$(MAKE) RCPROAM_ADPCM4=0 RCPROAM_LINK=0 RCPROAM_BUFFERED_AUDIO=0 RCPROAM_SPI_FLASH_TILES=0 RCPROAM_SPI_TILE_DIAG=0 RCPROAM_DIAG_240=1 all

spi-ids:
	$(MAKE) clean
	$(MAKE) RCPROAM_ADPCM4=0 RCPROAM_LINK=0 RCPROAM_BUFFERED_AUDIO=0 RCPROAM_SPI_FLASH_TILES=0 RCPROAM_SPI_TILE_DIAG=1 RCPROAM_DIAG_240=1 all

spi-tiles:
	$(MAKE) clean
	$(MAKE) RCPROAM_ADPCM4=0 RCPROAM_LINK=0 RCPROAM_BUFFERED_AUDIO=0 RCPROAM_SPI_FLASH_TILES=1 RCPROAM_SPI_TILE_DIAG=0 RCPROAM_DIAG_240=1 all

# Supplied menu/countdown/finish MP3s; existing gameplay SFX stay encoded.
audio:
	$(PYTHON) ../tools/build_menu_audio.py
	$(MAKE) all

finish-audio:
	$(PYTHON) ../tools/build_finish_jingle.py
	$(MAKE) all

validate:
	$(PYTHON) ../tools/validate_menu_transaction.py
	$(PYTHON) ../tools/validate_mouse_input.py
	$(PYTHON) ../tools/validate_handling.py
	$(PYTHON) ../tools/validate_title_cursor.py
	$(PYTHON) ../tools/validate_loading_progress.py
	$(PYTHON) ../tools/validate_background_prefetch.py
	$(PYTHON) ../tools/validate_spi_pipeline.py
	$(PYTHON) ../tools/validate_sprite_lookup.py
	$(PYTHON) ../tools/validate_ai_schedule.py
	$(PYTHON) ../tools/validate_camera_heads.py
	$(PYTHON) ../tools/validate_rom_hud.py
	$(PYTHON) ../tools/validate_sprite_priority.py
	$(PYTHON) ../tools/validate_network.py
	$(PYTHON) ../tools/validate_overview_hud.py
	$(PYTHON) ../tools/validate_contact_equivalence.py
	$(PYTHON) ../tools/validate_physics_probe_equivalence.py
	$(PYTHON) ../tools/validate_series.py
	$(PYTHON) ../tools/validate_supplied_audio.py
	$(PYTHON) ../tools/validate_music_banks.py
	$(PYTHON) ../tools/validate_results.py
	$(PYTHON) ../tools/validate_results_raster.py
	$(PYTHON) ../tools/validate_build_layout.py
	$(PYTHON) ../tools/validate_pass149_avr_immediates.py
	$(PYTHON) ../tools/validate_pass150_track_assets.py
	$(PYTHON) ../tools/validate_pass165_ram_chain_zero.py
	$(PYTHON) ../tools/validate_pass169_fresh_vsync.py
	$(PYTHON) ../tools/validate_pass222_asm_compositor.py
	$(PYTHON) ../tools/validate_pass223_physics.py
	$(PYTHON) ../tools/validate_pass225_ai_contact.py
	$(PYTHON) ../tools/validate_pass226_audio_camera.py
	$(PYTHON) ../tools/validate_pass231_motor_audio.py
	$(PYTHON) ../tools/validate_pass232_banner_ai.py
	$(PYTHON) ../tools/validate_pass233_link.py
	$(PYTHON) ../tools/validate_pass234_frontend.py
	$(PYTHON) ../tools/validate_pass235_mux_particles.py
	$(PYTHON) ../tools/validate_pass236_gui_bank.py
	$(PYTHON) ../tools/validate_pass237_race_positions.py
	$(PYTHON) ../tools/validate_pass238_lap_feedback.py
	$(PYTHON) ../tools/validate_hud_scroll.py
	$(PYTHON) ../tools/validate_track_catalog.py
	$(PYTHON) ../tools/validate_pass210_diskio_microfat.py
	$(PYTHON) ../tools/validate_pass220_fused_adpcm_vram.py
	$(PYTHON) ../tools/validate_pass221_sync_vram_audio.py

.PHONY: audio finish-audio all clean size validate adpcm4 stock-audio video-only control128 control240 spi-ids spi-tiles
clean:
	-rm -rf *.o $(GAME).elf $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze $(GAME).base.uze $(GAME).map dep/* dep-win/*

# make clean must not parse dep files at all (a stale one would stop it).
ifeq ($(filter clean,$(MAKECMDGOALS)),)
# On Linux/WSL also skip any .d left by a Windows build in dep/.
ifeq ($(filter Windows_NT,$(OS)),)
-include $(shell mkdir -p $(DEPDIR) 2>/dev/null; grep -Ls "^ *[A-Za-z]:[\\/]" $(DEPDIR)/*.d 2>/dev/null)
else
-include $(shell mkdir -p $(DEPDIR) 2>/dev/null) $(wildcard $(DEPDIR)/*.d)
endif
endif

assets:
	$(PYTHON) ../tools/build_track_surface.py
	$(PYTHON) ../tools/build_track_catalog.py
	$(PYTHON) ../tools/build_surface_compact.py
	$(PYTHON) ../tools/build_compact_cars.py
	$(PYTHON) ../tools/build_results_assets.py

.PHONY: assets

un_minimal_avr.o: $(UZENET_FIRMWARE)/client/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

rcf1_netplay.o: ../rcf1_netplay.c ../rcf1_netplay.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

.PHONY: net-compat-force
../assets/network_compat.h: net-compat-force ../assets/sprite_opacity.inc
	$(PYTHON) ../tools/net_compat.py
rcp_online.o: ../assets/network_compat.h
