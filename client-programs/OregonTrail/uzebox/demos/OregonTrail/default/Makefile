###############################################################################
# Oregon Trail - 280x192 SPI-RAM HGR renderer test
# Expected location: uzebox/demos/OregonTrail/default
###############################################################################
PROJECT = OregonTrail85
GAME    = OregonTrail85
# Final SD-card image name must remain FAT 8.3 so the game can reopen its own
# UZE and stream the packrom-appended dependency through Bootloader5 via
# project-local Bootlite.
ROM_BASENAME = OREGON85
ROM_UZE      = $(ROM_BASENAME).UZE
DATA_FILE    = ../data/generated/sd/OTRELEASE.BIN

# Select one decoded original screen for the flash->SPI renderer test.
# MIXED=1 defaults to STATUS: authentic PRAIRIE.IMA upper art plus SRAM text.
SCENE ?= HUNT
MIXED ?= 0
TEXT_SPLIT ?= 60
STARTUP ?= 1
SPRITE_TEST ?= 0
SPRITE_COUNT ?= 6
A2TEXT_RENDERER ?= 0
LTO ?= 1
CALL_PROLOGUES ?= 1
BOOT_DIAG ?= 0

# Fine calibration of entry, first-line, and terminal manual HSYNC boundaries,
# in CPU clocks. Ordinary rendered scanlines stay fixed at 1820 clocks.
ENTRY_TRIM ?= 4
FIRST_DELAY ?= 0
FINAL_DELAY ?= 0
export A2HGR_ENTRY_HSYNC_TRIM := $(ENTRY_TRIM)
export A2HGR_FIRST_LINE_DELAY := $(FIRST_DELAY)
export A2HGR_FINAL_HSYNC_DELAY := $(FINAL_DELAY)

VALID_SCENES = L0 L1 L2 L3 L4 L5 L6 L7 L8 L9 L10 L11 L12 L13 L14 L15 L16 L17 M0 TS RIVER STATUS HUNT
ifeq ($(filter $(SCENE),$(VALID_SCENES)),)
$(error Invalid SCENE=$(SCENE). Valid values: $(VALID_SCENES))
endif
ifeq ($(SCENE),HUNT)
SCENE_FILE = ../data/generated/hunting/HUNT_STRESS.hgr
else
SCENE_FILE = ../data/generated/landmarks/$(SCENE).hgr
endif
INFO    = gameinfo.properties
MCU     = atmega644
TARGET  = $(GAME).elf

CC      = avr-gcc
KERNEL_DIR = ../../../kernel
PACKROM_DIR = ../../../bin

OBJDIR = obj
DEPDIR = dep
OUTDIR = bin
DIRS   = $(OBJDIR) $(DEPDIR) $(OUTDIR)

# VIDEO_MODE_PATH is interpreted from the kernel directory by defines.h.
VIDEO_MODE_PATH ?= ../demos/OregonTrail/videoModeApple2
KERNEL_OPTIONS  = -DUZEBOX -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=$(VIDEO_MODE_PATH)
KERNEL_OPTIONS += -DINTRO_LOGO=0 -DNO_FADER=1 -DNO_EEPROM_FORMAT=1
KERNEL_OPTIONS += -DINCLUDE_DEFAULT_WAVES=0
# Use the inline-mixer *ABI selection* only.  The stock Uzebox sound engine is
# not linked; audio/oregonAudioCore.s supplies update_sound/process_music and
# the tiny kernel-visible state.  Channel 5 must stay off so defines.h selects
# the 144-cycle no-PCM/no-UART timing contract.
KERNEL_OPTIONS += -DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=0 -DUART=0
KERNEL_OPTIONS += -DENABLE_MIXER=0
KERNEL_OPTIONS += -DA2HGR_ENTRY_HSYNC_TRIM=$(ENTRY_TRIM)
KERNEL_OPTIONS += -DA2HGR_FIRST_LINE_DELAY=$(FIRST_DELAY)
KERNEL_OPTIONS += -DA2HGR_FINAL_HSYNC_DELAY=$(FINAL_DELAY)
KERNEL_OPTIONS += -DA2TEXT_TEST=$(MIXED) -DA2TEXT_TEST_SPLIT=$(TEXT_SPLIT)
KERNEL_OPTIONS += -DA2STARTUP_FLOW=$(STARTUP)
KERNEL_OPTIONS += -DA2SPRITE_STRESS=$(SPRITE_TEST) -DA2SPRITE_STRESS_COUNT=$(SPRITE_COUNT)
KERNEL_OPTIONS += -DA2TEXT_RENDERER_ENABLE=$(A2TEXT_RENDERER)
KERNEL_OPTIONS += -DOREGON_BOOT_DIAG=$(BOOT_DIAG)

COMMON = -mmcu=$(MCU)
CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os
CFLAGS += -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder
CFLAGS += -MMD -MP -I"$(KERNEL_DIR)" -I"../videoModeApple2" $(KERNEL_OPTIONS)
ifeq ($(CALL_PROLOGUES),1)
CFLAGS += -mcall-prologues
endif
ifeq ($(LTO),1)
CFLAGS += -flto -fuse-linker-plugin
LTO_LDFLAGS = -flto -fuse-linker-plugin
endif
ASMFLAGS = $(COMMON) -Wall -gdwarf-2 -DF_CPU=28636360UL -I"$(KERNEL_DIR)" -I"../videoModeApple2" $(KERNEL_OPTIONS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) $(LTO_LDFLAGS) -Wl,-Map=$(OUTDIR)/$(GAME).map -Wl,-gc-sections -Wl,--relax

OBJECTS  = $(OBJDIR)/uzeboxVideoEngineCore.o
OBJECTS += $(OBJDIR)/uzeboxCore.o
OBJECTS += $(OBJDIR)/uzeboxVideoEngine.o
OBJECTS += $(OBJDIR)/spiram.o
OBJECTS += $(OBJDIR)/bootlite.o
ifeq ($(BOOT_DIAG),0)
OBJECTS += $(OBJDIR)/keyboard.o
endif
OBJECTS += $(OBJDIR)/oregonAudioCore.o
OBJECTS += $(OBJDIR)/a2hgr_codelets.o
ifeq ($(A2TEXT_RENDERER),1)
OBJECTS += $(OBJDIR)/a2text_codelets.o
OBJECTS += $(OBJDIR)/a2text_font.o
endif
ifeq ($(STARTUP),0)
OBJECTS += $(OBJDIR)/hunting_stress.o
endif
ifeq ($(BOOT_DIAG),0)
OBJECTS += $(OBJDIR)/high_scores.o
OBJECTS += $(OBJDIR)/grave_game.o
OBJECTS += $(OBJDIR)/raft_game.o
OBJECTS += $(OBJDIR)/party_state.o
OBJECTS += $(OBJDIR)/daily_sim.o
OBJECTS += $(OBJDIR)/oregon_float.o
OBJECTS += $(OBJDIR)/oregon_random.o
OBJECTS += $(OBJDIR)/stage_handoff.o
OBJECTS += $(OBJDIR)/embedded_stage.o
OBJECTS += $(OBJDIR)/oregon_ui.o
OBJECTS += $(OBJDIR)/startup_flow.o
OBJECTS += $(OBJDIR)/oregon_online.o $(OBJDIR)/oregon_uart.o
OBJECTS += $(OBJDIR)/oregon_exchange.o $(OBJDIR)/oregon_exchange_journal.o
endif
OBJECTS += $(OBJDIR)/resource_cache.o
OBJECTS += $(OBJDIR)/$(GAME).o

all: preflight audio-symbol-check $(OUTDIR)/$(TARGET) $(OUTDIR)/$(GAME).hex $(OUTDIR)/$(GAME).lss $(OUTDIR)/$(ROM_UZE) size

generated:
	python3 ../tools/gen_a2hgr_codelets.py ../videoModeApple2/a2hgr_codelets.inc
	python3 ../tools/gen_a2text_codelets.py ../videoModeApple2/a2text_codelets.inc
	python3 ../tools/extract_mecc_font.py ../reference/disks/Oregon_Trail_Disk_1_of_2.dsk ../data/generated/font --c-inc ../data/generated/font/mecc_font.inc --a2text-inc ../videoModeApple2/a2text_font.inc
	python3 ../tools/extract_mecc_boot_title.py ../reference/disks/Oregon_Trail_Disk_1_of_2.dsk ../data/generated/startup --c-inc ../data/generated/startup/mecc_boot_title.inc
	python3 ../tools/build_hunting_stress_assets.py ../reference/screenshots/hunting_sprite_reference.png ../data/generated/hunting
	python3 ../tools/build_hunt_engine_assets.py
	python3 ../tools/build_hunt_scenery_assets.py
	python3 ../tools/build_grave_assets.py
	python3 ../tools/build_startup_assets.py ../reference/extracted/side1/FIRST.IMA ../data/generated/startup
	python3 ../tools/build_daily_assets.py
	python3 ../tools/build_raft_assets.py
	python3 ../tools/build_raft_audio.py
	python3 ../tools/build_raft_graphics_work.py
	python3 ../tools/build_store_art.py
	python3 ../tools/build_menu_pages.py
	python3 ../tools/build_runtime_blob.py --root ..
	python3 ../tools/build_runtime_cache.py ../reference/extracted/side1 ../data/generated ../data/generated/sd --side2 ../reference/extracted/side2
	python3 ../tools/bin_to_progmem.py $(SCENE_FILE) ../data/generated/landmarks/test_scene_progmem.inc --symbol=test_scene_hgr
	@echo "Renderer test scene: $(SCENE)  MIXED=$(MIXED) TEXT_SPLIT=$(TEXT_SPLIT)"
	@echo "Startup/menu flow: $(STARTUP)"
	@echo "Sprite stress: $(SPRITE_TEST)  moving sprites=$(SPRITE_COUNT)"
	@echo "HSYNC edge calibration: ENTRY_TRIM=$(ENTRY_TRIM) FIRST_DELAY=$(FIRST_DELAY) FINAL_DELAY=$(FINAL_DELAY) clocks"

preflight: generated
	cd .. && python3 tools/project_preflight.py
	cd .. && python3 tools/verify_hunting_stress.py --sprites $(SPRITE_COUNT)
	cd .. && python3 tools/verify_hunting_game.py
	cd .. && python3 tools/verify_hunt_random.py
	cd .. && python3 tools/verify_hunt_spawn.py
	cd .. && python3 tools/verify_hunt_field.py
	cd .. && python3 tools/verify_hunt_motion.py
	cd .. && python3 tools/verify_hunt_projectile.py
	cd .. && python3 tools/verify_hunt_hunter.py
	cd .. && python3 tools/verify_hunt_replay.py
	cd .. && python3 tools/verify_hunt_timing_contract.py
	cd .. && python3 tools/verify_hunt_stream.py
	cd .. && python3 tools/verify_ima.py
	cd .. && python3 tools/verify_startup_flow.py
	cd .. && python3 tools/verify_ui_commands.py
	cd .. && python3 tools/verify_presentation_polish.py
	cd .. && python3 tools/verify_uzenet.py
	cd .. && python3 tools/verify_online_trades.py
	cd .. && python3 tools/verify_exchange_journal.py
	cd .. && python3 tools/verify_high_scores.py
	cd .. && python3 tools/verify_score_rules.py
	cd .. && python3 tools/verify_embedded_stage.py
	cd .. && python3 tools/verify_party_raft.py
	cd .. && python3 tools/verify_raft_render.py
	cd .. && python3 tools/verify_raft_graphics_work.py
	cd .. && python3 tools/verify_raft_graphics_work.py --reuse-audio-scratch
	cd .. && python3 tools/verify_raft_work.py
	cd .. && python3 tools/verify_raft_resume.py
	cd .. && python3 tools/verify_raft_resume_pixels.py
	cd .. && python3 tools/verify_raft_loss.py
	cd .. && python3 tools/verify_raft_dialog.py
	cd .. && python3 tools/verify_raft_dialog_pixels.py
	cd .. && python3 tools/verify_raft_progress.py
	cd .. && python3 tools/verify_raft_missed.py
	cd .. && python3 tools/verify_raft_glide.py
	cd .. && python3 tools/verify_raft_landing.py
	cd .. && python3 tools/verify_daily_sim.py
	cd .. && python3 tools/verify_oregon_float.py
	cd .. && python3 tools/verify_medical_factors.py
	cd .. && python3 tools/verify_journey_events.py
	cd .. && python3 tools/verify_weather_event_math.py
	cd .. && python3 tools/verify_river_game.py
	cd .. && python3 tools/verify_river_math.py
	cd .. && python3 tools/verify_river_branches.py
	cd .. && python3 tools/verify_rare_rivers.py
	cd .. && python3 tools/verify_ferry_no_loss.py
	cd .. && python3 tools/verify_river_reachability.py
	cd .. && python3 tools/verify_survival_rules.py
	cd .. && python3 tools/verify_snowbound.py
	cd .. && python3 tools/verify_fatigue_literal.py
	cd .. && python3 tools/verify_quantities.py
	cd .. && python3 tools/verify_lost_found.py
	cd .. && python3 tools/verify_trade_game.py
	cd .. && python3 tools/verify_trade_math.py
	cd .. && python3 tools/verify_forced_trade.py
	cd .. && python3 tools/verify_graves.py
	cd .. && python3 tools/verify_number_text.py
	cd .. && python3 tools/verify_oregon_random.py
	cd .. && python3 tools/verify_blank_vsync.py
	cd .. && python3 tools/verify_keyboard_input.py
	cd .. && python3 tools/verify_mecc_boot_title.py
	cd .. && python3 tools/verify_mecc_font.py
	cd .. && python3 tools/verify_runtime_cache.py
	cd .. && python3 tools/verify_dependency_contract.py
	cd .. && python3 tools/verify_bootlite.py

$(DIRS):
	mkdir -p $@

$(OBJDIR)/uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s generated | $(DIRS)
	$(CC) $(ASMFLAGS) -c $< -o $@
$(OBJDIR)/oregonAudioCore.o: ../audio/oregonAudioCore.s | $(DIRS)
	$(CC) $(ASMFLAGS) -c $< -o $@

# Verify that the game-specific audio core supplies the kernel-facing ABI.
audio-symbol-check: $(OBJDIR)/oregonAudioCore.o
	@avr-nm $< | grep -Eq '[[:space:]][Tt][[:space:]]+update_sound$$' || { echo "ERROR: custom update_sound missing"; exit 1; }
	@avr-nm $< | grep -Eq '[[:space:]][Tt][[:space:]]+process_music$$' || { echo "ERROR: custom process_music missing"; exit 1; }
	@avr-nm $< | grep -Eq '[[:space:]][Bb][[:space:]]+sound_enabled$$' || { echo "ERROR: custom sound_enabled missing"; exit 1; }
	@avr-nm $< | grep -Eq '[[:space:]][Bb][[:space:]]+mixer$$' || { echo "ERROR: custom mixer state missing"; exit 1; }
	@avr-nm $< | grep -Eq '[[:space:]][Bb][[:space:]]+tr4_barrel_lo$$' || { echo "ERROR: tr4_barrel_lo ABI missing"; exit 1; }
	@avr-nm $< | grep -Eq '[[:space:]][Bb][[:space:]]+tr4_barrel_hi$$' || { echo "ERROR: tr4_barrel_hi ABI missing"; exit 1; }
	@avr-nm $< | grep -Eq '[[:space:]][Bb][[:space:]]+tr4_params$$' || { echo "ERROR: tr4_params ABI missing"; exit 1; }
	@avr-nm $< | grep -Eq '[[:space:]][Tt][[:space:]]+OregonAudioSetToneStep$$' || { echo "ERROR: Oregon tone setter missing"; exit 1; }
	@avr-nm $< | grep -Eq '[[:space:]][Tt][[:space:]]+OregonAudioStopTone$$' || { echo "ERROR: Oregon tone stop missing"; exit 1; }
	@echo "Audio ABI: Oregon custom inline timing core + MECC tone oscillator present"
$(OBJDIR)/uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c generated | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/spiram.o: $(KERNEL_DIR)/spiram.s | $(DIRS)
	$(CC) $(ASMFLAGS) -c $< -o $@
$(OBJDIR)/bootlite.o: ../bootlite.s ../bootlite.h | $(DIRS)
	$(CC) $(ASMFLAGS) -c ../bootlite.s -o $@
$(OBJDIR)/keyboard.o: $(KERNEL_DIR)/keyboard.c $(KERNEL_DIR)/keyboard.h | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/a2hgr_codelets.o: ../videoModeApple2/a2hgr_codelets.S ../videoModeApple2/a2hgr_codelets.inc generated | $(DIRS)
	$(CC) $(ASMFLAGS) -c $< -o $@
$(OBJDIR)/a2text_codelets.o: ../videoModeApple2/a2text_codelets.S ../videoModeApple2/a2text_codelets.inc | $(DIRS)
	$(CC) $(ASMFLAGS) -c $< -o $@
$(OBJDIR)/a2text_font.o: ../videoModeApple2/a2text_font.S ../videoModeApple2/a2text_font.inc | $(DIRS)
	$(CC) $(ASMFLAGS) -c $< -o $@
$(OBJDIR)/hunting_stress.o: ../hunting_stress.c ../hunting_stress.h ../data/generated/hunting/hunt_sprite.inc generated | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/high_scores.o: ../high_scores.c ../high_scores.h ../resource_cache.h ../data/generated/sd/runtime_cache.inc generated | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/grave_game.o: ../grave_game.c ../grave_game.h ../oregon_float.h ../data/generated/runtime/runtime_blob.inc ../data/generated/sd/runtime_cache.inc generated | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/raft_game.o: ../raft_game.c ../raft_game.h ../party_state.h | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/daily_sim.o: ../daily_sim.c ../daily_sim.h ../party_state.h ../data/generated/daily/climate.inc | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/oregon_random.o: ../oregon_random.c ../oregon_random.h ../party_state.h | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJDIR)/party_state.o: ../party_state.c ../party_state.h ../stage_handoff.h | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/stage_handoff.o: ../stage_handoff.c ../stage_handoff.h | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/embedded_stage.o: ../embedded_stage.c ../embedded_stage.h ../bootlite.h | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/hunting_game.o: ../hunting_game.c ../hunting_game.h ../resource_cache.h ../data/generated/sd/runtime_cache.inc ../data/generated/runtime/runtime_blob.inc generated | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/oregon_ui.o: ../ui/oregon_ui.c ../ui/oregon_ui.h ../resource_cache.h ../data/generated/sd/runtime_cache.inc ../data/generated/runtime/runtime_blob.inc ../data/generated/font/mecc_font.inc generated | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/startup_flow.o: ../startup_flow.c ../startup_flow.h ../high_scores.h ../ui/oregon_ui.h ../resource_cache.h ../hunting_game.h ../data/generated/sd/runtime_cache.inc ../data/generated/runtime/runtime_blob.inc generated | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/resource_cache.o: ../resource_cache.c ../resource_cache.h ../data/generated/sd/runtime_cache.inc generated | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/oregon_exchange.o: ../online/oregon_exchange.c | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/oregon_exchange_journal.o: ../online/oregon_exchange_journal.c | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/oregon_online.o: ../online/oregon_online.c | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/oregon_uart.o: ../online/oregon_uart.c | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/$(GAME).o: ../$(GAME).c generated | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUTDIR)/$(TARGET): $(OBJECTS) | $(DIRS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@
$(OUTDIR)/%.hex: $(OUTDIR)/$(TARGET)
	avr-objcopy -O ihex -R .eeprom $< $@
	cp $@ ./
$(OUTDIR)/%.lss: $(OUTDIR)/$(TARGET)
	avr-objdump -h -S $< > $@
$(OUTDIR)/$(ROM_UZE): $(OUTDIR)/$(TARGET) $(OUTDIR)/$(GAME).hex $(DATA_FILE) ../$(INFO) ../tools/verify_uze_dependency.py ../tools/verify_program_budget.py | preflight
	python3 ../tools/verify_program_budget.py $(OUTDIR)/$(TARGET)
	$(PACKROM_DIR)/packrom $(OUTDIR)/$(GAME).hex $@ ../$(INFO)
	python3 ../tools/verify_uze_dependency.py $@ $(DATA_FILE)
	python3 ../tools/stage_container.py --verify $@
	cp $@ ./$(ROM_UZE)

$(DATA_FILE): generated
	$(MAKE) -f Makefile.stage STAGE_KIND=raft STAGE_ID=1 STAGE_DIR=raft-stage
	$(MAKE) -f Makefile.stage STAGE_KIND=journey STAGE_ID=2 STAGE_DIR=journey-stage
	python3 ../tools/build_raft_release.py

size-objects: $(OBJECTS)
	@echo "--- AVR object sizes before link ---"
	avr-size $(OBJECTS)

size: $(OUTDIR)/$(TARGET)
	avr-size -C --mcu=$(MCU) $<

boot-diag:
	$(MAKE) clean
	$(MAKE) BOOT_DIAG=1
	@echo "BOOT DIAGNOSTIC (Bootloader5-only Bootlite delegation): run OREGON85.UZE once, then decode/send eeprom.bin"

stage-diag: generated
	$(MAKE) -f Makefile.stage STAGE_ID=1
	python3 ../tools/build_stage_diagnostic.py
	$(MAKE) -f Makefile.stage STAGE_ID=0
	../../../bin/packrom stage-diag/0/stage.hex stage-diag/OREGON85.UZE stage-diag/outer.properties
	python3 ../tools/verify_uze_dependency.py stage-diag/OREGON85.UZE stage-diag/STAGES.BIN
	python3 ../tools/stage_container.py --verify stage-diag/OREGON85.UZE
	python3 ../tools/verify_embedded_stage.py
	@echo "STAGE DIAGNOSTIC: copy only stage-diag/OREGON85.UZE to an isolated test SD directory"

clean:
	rm -rf $(DIRS) $(GAME).hex $(GAME).uze $(ROM_UZE) OREGON85.uze OregonTrail85.uze

.PHONY: all boot-diag stage-diag clean generated preflight audio-symbol-check size-objects
-include $(wildcard $(DEPDIR)/*.d)

$(OBJDIR)/oregon_float.o: ../oregon_float.c ../oregon_float.h | $(DIRS)
	$(CC) $(CFLAGS) -c $< -o $@
