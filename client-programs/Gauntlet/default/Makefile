.DEFAULT_GOAL := all
.SUFFIXES:
MCU = atmega644
KERNEL_DIR ?= ../kernel
PYTHON ?= python
AVR_PREFIX ?= avr-
CC = "$(AVR_PREFIX)gcc"
VM14_DIR := $(abspath ../videoMode14)
OPTIONS = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=$(VM14_DIR) -DINTRO_LOGO=0
OPTIONS += -DGAUNTLET_STREAM=1 -DVM14_SCROLL240=2 -DSCREEN_TILES_V=24
WRAP_RENDERER ?= 1
TAS_COMPAT ?= 0
# Normal cartridges offer Uzenet explicitly in the player-count menu.
UZENET ?= $(if $(filter 1,$(TAS_COMPAT)),0,1)
LINK_CABLE ?= 0
UZENET_FW ?= C:/uzenet-master/custom-firmware
OPTIONS += -DGAUNTLET_UZENET=$(UZENET)
OPTIONS += -DGAUNTLET_LINK_CABLE=$(LINK_CABLE)
LOCAL_PREVIEW ?= $(if $(filter 1,$(TAS_COMPAT)),0,1)
OPTIONS += -DGAUNTLET_LOCAL_PREVIEW=$(LOCAL_PREVIEW)
DIAGNOSTICS ?= $(TAS_COMPAT)
PASSWORDS ?= $(TAS_COMPAT)
TEST_PRESET ?= $(TAS_COMPAT)
OPTIONS += -DGAUNTLET_TEST_PRESET=$(TEST_PRESET)
BL5 ?= $(if $(filter 1,$(TAS_COMPAT)),0,1)
OPTIONS += -DGAUNTLET_BL5=$(BL5)
# No game code uses EEPROM; BL5 owns boot metadata and future saves are separate.
# Keep the historical initializer in the reference image.
ifeq ($(TAS_COMPAT),0)
OPTIONS += -DNO_EEPROM_FORMAT=1 -fno-common
Gauntlet.o: C_SIZE_FLAGS += -fno-tree-dce -fno-tree-coalesce-vars -fno-tree-forwprop
monsters.o: C_SIZE_FLAGS += -fno-tree-forwprop
link.o: C_SIZE_FLAGS += -fno-tree-dce -fira-algorithm=CB
Gauntlet.o: C_SIZE_FLAGS += -fno-tree-reassoc
Gauntlet.o: C_SIZE_FLAGS += -fno-tree-fre
Gauntlet.o: C_SIZE_FLAGS += -ftree-loop-optimize
Gauntlet.o: C_SIZE_FLAGS += -fno-if-conversion
bootfs.o: C_SIZE_FLAGS += -fno-guess-branch-probability
monsters.o: C_SIZE_FLAGS += -ftree-forwprop
endif
OPTIONS += -DGAUNTLET_TAS_COMPAT=$(TAS_COMPAT)
OPTIONS += -DGAUNTLET_DIAGNOSTICS=$(DIAGNOSTICS)
OPTIONS += -DGAUNTLET_PASSWORDS=$(PASSWORDS)
OPTIONS += -DGAUNTLET_WRAP_RENDERER=$(WRAP_RENDERER)
OPTIONS += -DSOUND_MIXER=3 -DENABLE_MIXER=0 -DAPU_MIXER_ENABLE=1
OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=187 -DAUDIO_OUT_VSYNC_CYCLES=66
OPTIONS += -DSPRITES_AUTO_PROCESS=0 -DSPRITES_VSYNC_PROCESS=0 -DVM14_RUNTIME_PALETTE=0
OPTIONS += -DMAX_SPRITES=0 -DRAM_TILES_COUNT=1 -DSCROLLING=0 -DVRAM_TILES_H=30 -DVRAM_TILES_V=24 -DRTLIST_ENABLE=0
CFLAGS = -mmcu=$(MCU) -Os -g -Wall -Wextra -std=gnu99 -DF_CPU=28636360UL
CFLAGS += -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder -fno-tree-switch-conversion -fno-strict-aliasing
CFLAGS += -I"$(KERNEL_DIR)" -I../videoMode14 -I.. $(OPTIONS)
CFLAGS += $(EXTRA_CFLAGS)
# Share C register-save sequences and favor compact foreground allocation.
# The raster, mixer and kernel SPI assembly is sealed by fixed-raster-calls.h.
# Ordinary foreground assembly can use linker-shortened calls and jumps.
# main's OS_task attribute avoids permanent unnecessary saves.
C_SIZE_FLAGS = -mstrict-X -mcall-prologues -fno-move-loop-invariants -fno-tree-loop-optimize -fira-algorithm=priority
link.o: C_SIZE_FLAGS += -fno-tree-ter -fno-inline
Gauntlet.o: C_SIZE_FLAGS += -fno-gcse -fno-tree-dominator-opts
monsters.o: C_SIZE_FLAGS += -fno-tree-pre -fno-tree-dce
SOURCES = $(KERNEL_DIR)/uzeboxVideoEngineCore.s $(KERNEL_DIR)/uzeboxCore.c
ifeq ($(TAS_COMPAT),1)
SOURCES += $(KERNEL_DIR)/uzeboxVideoEngine.c
else
SOURCES += ../kernel/video.S ../kernel/controllers.S
endif
SOURCES += $(KERNEL_DIR)/spiram.s
ifeq ($(BL5),1)
SOURCES += ../bootfs.c
SOURCES += ../bootfs-io.S
else
OPTIONS += -DPF_USE_LSEEK=1
SOURCES += $(KERNEL_DIR)/petitfatfs/pff.c ../diskio.c
pff.o: C_SIZE_FLAGS += -fno-tree-ter
diskio.o: C_SIZE_FLAGS = -mstrict-X -mcall-prologues -fno-tree-ter -fno-move-loop-invariants
endif
SOURCES += ../Gauntlet.c ../actor-probes.S ../game-state.S ../combat-helpers.S ../monsters.c ../door-queue.S ../lobber-ai.S ../object-erase.S ../interactions.S ../link.c ../sound.s ../audio/2a03.c ../audio/game_audio.c ../audio/speech.c
SOURCES += ../video-init.S ../nes-cache.S ../foreground.S
SOURCES += ../packed-level.S
SOURCES += ../loader-helpers.S
SOURCES += ../hero-loader.S ../front-loader.S ../front-menu.S
SOURCES += ../route-loader.S ../error-screen.S ../pause-loader.S
SOURCES += ../hot-orchestration.S
SOURCES += ../health-clock.S
SOURCES += ../enemy-fire.S
SOURCES += ../fireball-tick.S
SOURCES += ../pursuit.S ../contents.S ../projectile-impact.S ../slime.S ../shots-tick.S
SOURCES += ../player-death.S ../dragon-defeat.S ../monster-init.S ../scene-loader.S
SOURCES += ../special-draw.S ../player-draw.S ../prepare-view.S
SOURCES += ../player-tick.S ../network/join-codec.S
SOURCES += ../world-loader.S
SOURCES += ../save-players.S ../save-menu.S ../actor-scan.S ../pickups.S
SOURCES += ../frame-helpers.S ../menu.S
ifeq ($(UZENET),1)
CFLAGS += -I$(UZENET_FW)/include -I$(UZENET_FW)/client
SOURCES += ../network/policy.S ../network/requests.S ../network/bootstrap.S ../network/uart.c $(UZENET_FW)/client/un_minimal_avr.S
../network/compat.h: FORCE $(filter-out ../network/compat.h,$(wildcard ../*.c ../*.h ../*.inc ../*.S ../audio/* ../videoMode14/* ../network/* ../normal-asm/*.S))
	"$(PYTHON)" ../tools/network_compat.py "$(EXTRA_CFLAGS) TEST_PRESET=$(TEST_PRESET)"
link.o requests.o: ../network/compat.h
endif
SOURCES += ../preview.c
SOURCES += ../preview-motion.S
SOURCES += ../results-award.S ../special-art.S ../effects.S ../dragon.S ../player-motion.S
SOURCES += ../monster-move.S ../actor-retire.S
# The canonical normal128K cartridge uses maintained assembly for every
# project translation unit. C remains the oracle/alternate-configuration path.
ASM_RUNTIME_CANONICAL := $(if $(filter 0:1:0:1:0:0:0:1:1:atmega644:../kernel,$(TAS_COMPAT):$(UZENET):$(LINK_CABLE):$(LOCAL_PREVIEW):$(DIAGNOSTICS):$(PASSWORDS):$(TEST_PRESET):$(BL5):$(WRAP_RENDERER):$(MCU):$(KERNEL_DIR)),1,0)
ifneq ($(strip $(EXTRA_CFLAGS)),)
ASM_RUNTIME_CANONICAL := 0
endif
ifneq ($(origin CFLAGS),file)
ASM_RUNTIME_CANONICAL := 0
endif
ifneq ($(origin OPTIONS),file)
ASM_RUNTIME_CANONICAL := 0
endif
ifneq ($(origin SOURCES),file)
ASM_RUNTIME_CANONICAL := 0
endif
ASM_RUNTIME ?= $(ASM_RUNTIME_CANONICAL)
ifeq ($(ASM_RUNTIME),1)
ifneq ($(ASM_RUNTIME_CANONICAL),1)
$(error ASM_RUNTIME=1 supports the canonical normal128K configuration; use ASM_RUNTIME=0 for alternate settings)
endif
SOURCES := $(foreach source,$(SOURCES),$(if $(filter %.c,$(source)),../normal-asm/$(basename $(notdir $(source))).S,$(source)))
.PHONY: normal-asm-contract
normal-asm-contract:
	"$(PYTHON)" ../tools/check_normal_asm_contract.py --uzenet-fw "$(UZENET_FW)"
$(addsuffix .o,$(basename $(notdir $(wildcard ../normal-asm/*.S)))): | normal-asm-contract
endif
.PHONY: runtime-sources
runtime-sources:
	@printf '%s\n' $(SOURCES)
.asm-runtime-config: FORCE
	"$(PYTHON)" ../tools/make_support.py tas-config .asm-runtime-config $(ASM_RUNTIME)
OBJECTS = $(addsuffix .o,$(basename $(notdir $(SOURCES))))
FIXED_ASSEMBLY = uzeboxVideoEngineCore.s uzeboxVideoEngine.s spiram.s sound.s nes-cache.S
LINK_LAYOUT = $(if $(filter 1,$(TAS_COMPAT)),tas-layout.ld,foreground-layout.ld)
.PHONY: all assets size
.PHONY: FORCE
.tas-config: FORCE
	"$(PYTHON)" ../tools/make_support.py tas-config .tas-config $(TAS_COMPAT)
.uzenet-config: FORCE
	"$(PYTHON)" ../tools/make_support.py uzenet-config .uzenet-config $(UZENET)
.link-cable-config: FORCE
	"$(PYTHON)" ../tools/make_support.py link-cable-config .link-cable-config $(LINK_CABLE)
.preview-config: FORCE
	"$(PYTHON)" ../tools/make_support.py preview-config .preview-config $(LOCAL_PREVIEW)
.password-config: FORCE
	"$(PYTHON)" ../tools/make_support.py password-config .password-config $(PASSWORDS)
.bl5-config: FORCE
	"$(PYTHON)" ../tools/make_support.py bl5-config .bl5-config $(BL5)
.diagnostics-config: FORCE
	"$(PYTHON)" ../tools/make_support.py diagnostics-config .diagnostics-config $(DIAGNOSTICS)
.test-preset-config: FORCE
	"$(PYTHON)" ../tools/make_support.py test-preset-config .test-preset-config $(TEST_PRESET)
all: SPEECH.DAT GUI.DAT PAUSE.DAT GAUNT128.UZE Gauntlet.hex Gauntlet.sym size
all: MUS04.DAT MUS05.DAT MUS06.DAT MUS07.DAT MUS09.DAT MUS10.DAT DEMO.DAT
MUS04.DAT MUS05.DAT MUS06.DAT MUS07.DAT MUS09.DAT MUS10.DAT: ../tools/export_music_tracks.py ../tools/export_audio.py
	"$(PYTHON)" ../tools/export_music_tracks.py
DEMO.DAT: ../tools/export_demo.py ../build/attract/inputs.jsonl
	"$(PYTHON)" ../tools/export_demo.py
# Migrated compiler assembly uses -g0: extra GAS debug-line labels inhibit
# CALL/RET relaxation and otherwise add22bytes to this linked cartridge.
define compile_source
$(basename $(notdir $(1))).o: $(1) Makefile .asm-runtime-config .tas-config .uzenet-config .link-cable-config .preview-config .password-config .bl5-config .diagnostics-config .test-preset-config level.h $(wildcard ../videoMode14/* ../audio/*) scroll240sprites/generated.s
	$(CC) $(CFLAGS) $(if $(filter ../normal-asm/%,$(1)),-g0,) -MMD -MP $(if $(filter .s .S,$(suffix $(1))),-x assembler-with-cpp $(if $(filter $(notdir $(1)),$(FIXED_ASSEMBLY)),-include ../fixed-raster-calls.h),$$(C_SIZE_FLAGS)) -c $$< -o $$@
endef
$(foreach source,$(SOURCES),$(eval $(call compile_source,$(source))))
level.h: ../tools/export_level.py ../tools/level_animation.py ../tools/sfx_storage.py ../tools/sfx_source.json ../tools/level_death_art.py ../tools/export_special_art.py ../tools/codec.json ../build/levels/000.ppu ../build/levels/000.cpu
	"$(PYTHON)" ../tools/export_level.py
ENDING.DAT: ../tools/export_ending.py
	"$(PYTHON)" ../tools/export_ending.py
# The exporter also refreshes ending_data.h; finish it before compiling its
# consumers, including parallel builds after changing the story asset.
Gauntlet.o frame-helpers.o: ENDING.DAT ../ending_data.h
assets:
	"$(PYTHON)" ../tools/export_walls.py
	"$(PYTHON)" ../tools/export_routes.py
	"$(PYTHON)" ../tools/export_characters.py
	"$(PYTHON)" ../tools/export_levels.py
	"$(PYTHON)" ../tools/export_frontend.py
	"$(PYTHON)" ../tools/export_music_tracks.py
	"$(PYTHON)" ../tools/export_demo.py
	"$(PYTHON)" ../tools/export_speech.py
	"$(PYTHON)" ../tools/export_gui.py
SPEECH.DAT: ../tools/export_speech.py level.h
	"$(PYTHON)" ../tools/export_speech.py
speech.o: SPEECH.DAT
GUI.DAT: ../tools/sfx_storage.py ../tools/sfx_source.json ../tools/export_gui.py ../tools/hud_font.json ../tools/codec.json ../player_codec.h
	"$(PYTHON)" ../tools/export_gui.py
PAUSE.DAT: FRNTALL.DAT ../tools/export_save_panels.py ../tools/export_pause.py ../player_codec.h ../build/menu-effects/pause.png ../build/menu-effects/pause.ppu .password-config
	"$(PYTHON)" ../tools/export_pause.py --passwords $(PASSWORDS)
# Both exporters also write headers used by the following objects. Keep those
# consumers behind generation when building in parallel or changing profiles.
Gauntlet.o: PAUSE.DAT
FRNTALL.DAT: ../tools/export_frontend.py .uzenet-config
	"$(PYTHON)" ../tools/export_frontend.py --uzenet $(UZENET)
Gauntlet.o menu.o game_audio.o: FRNTALL.DAT
Gauntlet.elf: $(OBJECTS) $(LINK_LAYOUT)
	$(CC) -mmcu=$(MCU) -Wl,--relax -Wl,--gc-sections -Wl,-Map=Gauntlet.map -Wl,-T,$(LINK_LAYOUT) -Wl,--section-start=.data=0x800e00 $(OBJECTS) -o $@
Gauntlet.bin: Gauntlet.elf
	"$(AVR_PREFIX)objcopy" -O binary -R .eeprom $< $@
Gauntlet.hex: Gauntlet.elf
	"$(AVR_PREFIX)objcopy" -O ihex -R .eeprom $< $@
Gauntlet.sym: Gauntlet.elf
	"$(AVR_PREFIX)nm" -n $< > $@
ifeq ($(BL5),1)
UZE_ASSETS = FRNTALL.DAT GUI.DAT HEROES.DAT PAUSE.DAT ROUTCMP.DAT SPEECH.DAT DEMO.DAT MUSCMP.DAT
UZE_ASSETS += LVLCMP.DAT ENDING.DAT
endif
LVLCMP.DAT: ../tools/level_compression.py $(wildcard LVL[0-9][0-9][0-9].DAT) HEROES.DAT
	"$(PYTHON)" ../tools/level_compression.py
MUSCMP.DAT: ../tools/compress_screen_assets.py ../tools/level_compression.py ROUTES.DAT MUS04.DAT MUS05.DAT MUS06.DAT MUS07.DAT MUS09.DAT MUS10.DAT
	"$(PYTHON)" ../tools/compress_screen_assets.py
# The exporter writes both outputs. Serialize recovery of a missing route file
# behind music generation, including with parallel make on older GNU Make.
ROUTCMP.DAT: MUSCMP.DAT
	"$(PYTHON)" ../tools/compress_screen_assets.py
GAUNT128.UZE: Gauntlet.bin ../tools/packrom.cpp ../tools/make_support.py ../tools/uze_assets.py ../assets.def $(UZE_ASSETS)
	"$(PYTHON)" ../tools/make_support.py pack $< $@ Gauntlet
size: Gauntlet.elf
	"$(PYTHON)" ../tools/make_support.py size $< "$(AVR_PREFIX)size" Gauntlet
# Source-list dry runs must not load dependencies from another host.
ifneq ($(INCLUDE_DEPS),0)
-include $(OBJECTS:.o=.d)
endif
