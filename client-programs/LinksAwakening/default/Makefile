# Link's Awakening DX. Run make here, as with other Uzebox games.
.SUFFIXES:
PROJECT = LinksAwakening
PROFILE ?= game
DIAGNOSTIC ?= 0
CONTROLLER_NES ?= 0
CHAIN_IMAGE ?= 0
MCU = atmega644
KERNEL_DIR ?= ../kernel
PYTHON ?= $(if $(filter Windows_NT,$(OS)),python,python3)
AVR_PREFIX ?= avr-
CC = "$(AVR_PREFIX)gcc"
OBJCOPY = "$(AVR_PREFIX)objcopy"
OBJDUMP = "$(AVR_PREFIX)objdump"
NM = "$(AVR_PREFIX)nm"
SIZE = "$(AVR_PREFIX)size"
GAME = $(if $(filter game ladx,$(PROFILE)),LinksAwakening,$(PROFILE))
OUT = $(if $(filter game ladx,$(PROFILE)),.,$(PROFILE))
TARGET = $(OUT)/$(GAME).elf
VM14_DIR := $(abspath ../videoMode14)
UZENET_FIRMWARE ?= $(firstword $(wildcard ../../../../uzenet-master/custom-firmware) C:/uzenet-master/custom-firmware)
PACKROM ?= combat/packrom$(if $(filter Windows_NT,$(OS)),.exe)
PACKROM_SOURCE = ../../../tools/packrom/packrom.cpp
ADVENTURE_DIR = $(if $(filter 0,$(DIAGNOSTIC)),.,$(OUT))
OPTIONS = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=$(VM14_DIR) -DINTRO_LOGO=0
OPTIONS += -DSOUND_MIXER=$(MIXER) -DENABLE_MIXER=0 -DSCREEN_TILES_V=$(ROWS)
ROWS = 18
OPTIONS += -DSPRITES_AUTO_PROCESS=$(SPRITES) -DSPRITES_VSYNC_PROCESS=$(SPRITES)
OPTIONS += -DVM14_SPRITE_INLINE_MASK=1 -DVM14_RUNTIME_PALETTE=$(PALETTE)
OPTIONS += -DMAX_SPRITES=$(ACTORS) -DRAM_TILES_COUNT=$(TILES) -DSCROLLING=$(SCROLL)
OPTIONS += -DVRAM_TILES_H=$(WIDTH) -DVRAM_TILES_V=$(HEIGHT) -DRTLIST_ENABLE=$(RESTORE)
MIXER = 2
SPRITES = 1
PALETTE = 1
ACTORS = 4
TILES = 32
SCROLL = 1
WIDTH = 32
HEIGHT = 32
RESTORE = 1
SOURCES = $(KERNEL_DIR)/uzeboxVideoEngineCore.s $(KERNEL_DIR)/uzeboxCore.c $(KERNEL_DIR)/uzeboxVideoEngine.c ../tools/sound.s
SPI_SOURCES = $(KERNEL_DIR)/spiram.s $(KERNEL_DIR)/petitfatfs/pff.c $(KERNEL_DIR)/petitfatfs/diskio.c
ASSETS =
ifneq ($(filter game ladx hybrid,$(PROFILE)),)
OPTIONS += -DVM14_BPP=4 -DPF_USE_LSEEK=1 -DSPRITE_RAM_ENABLE=1 -DVM14_ACTIVE_SHIFT_RIGHT=22
TILES = 60
SCROLL = 0
WIDTH = 20
HEIGHT = 18
SOURCES += ../storage.c $(SPI_SOURCES)
ifneq ($(filter game ladx,$(PROFILE)),)
SOURCES += ../LinksAwakening.c
ASSETS = LADX.DAT LADXBG.DAT
else
SOURCES += ../tools/hybrid.c ../tools/hybrid_decode.s $(OUT)/lookup.s
ASSETS = $(OUT)/fixture.h
endif
else ifeq ($(PROFILE),tilebench)
SOURCES += ../tools/tilebench.c $(SPI_SOURCES)
OPTIONS += -DPF_USE_LSEEK=1
PALETTE = 0
ASSETS = $(OUT)/fixture.h
else ifneq ($(filter sprites combat boss,$(PROFILE)),)
SOURCES += ../$(PROFILE).c ../tiles.s $(PROFILE)/lookup.s $(SPI_SOURCES)
SOURCES += ../audio.c foundation/gb_noise.c
MIXER = 3
OPTIONS += -DCUSTOM_SOUND_MIXER=1 -DAUDIO_OUT_HSYNC_CYCLES=$(if $(filter combat boss,$(PROFILE)),253,213) -DAUDIO_OUT_VSYNC_CYCLES=66
OPTIONS += -DPF_USE_LSEEK=1 -DVM14_SPI_SCANOUT=1
PALETTE = 0
ROWS = 16
ASSETS = $(OUT)/fixture.h
ifneq ($(filter combat boss,$(PROFILE)),)
OPTIONS += -DCOMBAT=1 -DCHAIN_IMAGE=$(CHAIN_IMAGE)
OPTIONS += -DLA_PAD8=1 -DLA_PAD8_NES=$(CONTROLLER_NES)
OPTIONS += -DLA_FIXED_VSYNC=1
SOURCES += $(KERNEL_DIR)/controllers.s
SOURCES += ../registers.c ../stream.c $(KERNEL_DIR)/keyboard.c
SOURCES += $(UZENET_FIRMWARE)/client/un_minimal_avr.S
OPTIONS += -I"$(UZENET_FIRMWARE)/client" -I"$(UZENET_FIRMWARE)/include"
ROWS = 18
ASSETS = combat/options.h combat/assets.h combat/intro.h combat/opening.h combat/dungeons.h combat/audio.h combat/sfx.h combat/parts.h combat/objects.h combat/cukeman.h combat/network-id.h combat/world.stamp
ifeq ($(CHAIN_IMAGE),4)
ASSETS += hideout/assets.h
endif
ifeq ($(CHAIN_IMAGE),5)
ASSETS += bowwow/assets.h forest/assets.h
endif
ifeq ($(CHAIN_IMAGE),6)
ASSETS += bottle/assets.h combat/BOTTLE.DAT
endif
ifeq ($(PROFILE),boss)
ASSETS += boss/boss.h
endif
endif
else ifneq ($(filter foundation foundation_base music,$(PROFILE)),)
ifneq ($(PROFILE),foundation_base)
MIXER = 3
OPTIONS += -DCUSTOM_SOUND_MIXER=1 -DAUDIO_OUT_HSYNC_CYCLES=213 -DAUDIO_OUT_VSYNC_CYCLES=66
SOURCES += ../audio.c foundation/gb_noise.c
else
OPTIONS += -DCUSTOM_SOUND_MIXER=0 -DFOUNDATION_NO_AUDIO=1 -DAUDIO_OUT_HSYNC_CYCLES=135 -DAUDIO_OUT_VSYNC_CYCLES=68
endif
ifeq ($(PROFILE),music)
SOURCES += ../tools/music.c ../registers.c ../stream.c $(SPI_SOURCES)
else
SOURCES += ../tools/foundation.c ../world.c
endif
else ifeq ($(PROFILE),m14test)
SOURCES += ../tools/video_test.c
else
$(error Unknown PROFILE $(PROFILE))
endif
ifneq ($(filter hybrid tilebench sprites combat boss foundation foundation_base music,$(PROFILE)),)
TILES = 1
ACTORS = 0
SPRITES = 0
RESTORE = 0
SCROLL = 0
WIDTH = 20
HEIGHT = 18
endif
ifeq ($(PROFILE),sprites)
HEIGHT = 16
endif
CFLAGS = -mmcu=$(MCU) -Os -g -Wall -Wextra -std=gnu99 -DF_CPU=28636360UL
CFLAGS += -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder -fno-tree-switch-conversion
ifneq ($(filter combat boss,$(PROFILE)),)
# Share AVR register saves and retain small helpers to limit flash growth.
CFLAGS += -mcall-prologues -fno-inline-small-functions -fno-inline-functions-called-once
CFLAGS += -fno-common
endif
CFLAGS += -I"$(KERNEL_DIR)" -I../videoMode14 -I.. $(OPTIONS)
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections -Wl,-Map=$(OUT)/$(GAME).map
# One-use world helpers fit better in their calling frame.
ifneq ($(filter 1 6,$(CHAIN_IMAGE)),)
$(OUT)/combat.o: CFLAGS += -finline-functions-called-once
endif
# These flags reduce register pressure and code size in the gameplay unit.
# Keep them off the cycle-counted assembly and the other profiles.
ifeq ($(PROFILE),combat)
$(OUT)/combat.o: CFLAGS += -fno-move-loop-invariants -fipa-pta
endif
OBJECTS = $(addprefix $(OUT)/,$(addsuffix .o,$(basename $(notdir $(SOURCES)))))
DEPS = $(OBJECTS:.o=.d)
MODE_FILES = $(wildcard ../videoMode14/*) ../mixer.s ../link_uart.s
.PHONY: all size clean test assets rooms music tilebench
all: $(TARGET) $(OUT)/$(GAME).hex $(OUT)/$(GAME).eep $(OUT)/$(GAME).lss $(OUT)/$(GAME).sym $(OUT)/$(GAME).uze size
ifeq ($(PROFILE):$(CHAIN_IMAGE),boss:0)
	"$(PYTHON)" ../tools/make_support.py boss boss .
endif
ifeq ($(PROFILE):$(CHAIN_IMAGE),combat:0)
all: adventure
.PHONY: adventure
adventure: $(OUT)/$(GAME).uze $(PACKROM)
	"$(PYTHON)" ../tools/make_support.py publish $(OUT) $(ADVENTURE_DIR) "$(PACKROM)"
endif
ifeq ($(origin PACKROM),file)
$(PACKROM): $(PACKROM_SOURCE) | combat/.directory
	$(CXX) -O2 $< -o $@
endif
define compile_source
$(OUT)/$(basename $(notdir $(1))).o: $(1) Makefile $(MODE_FILES) | $(OUT)/.directory $(ASSETS)
	$(CC) $$(CFLAGS) -MMD -MP -MF $$(@:.o=.d) $(if $(filter .s .S,$(suffix $(1))),-x assembler-with-cpp) -c $$< -o $$@
endef
$(foreach source,$(SOURCES),$(eval $(call compile_source,$(source))))
%/.directory:
	"$(PYTHON)" ../tools/make_support.py mkdir $(@D)
.directory:
	"$(PYTHON)" ../tools/make_support.py mkdir .
LADX.DAT: ../tools/export_ladx.py ../tools/ladx_rooms.py ../tools/spi_tiles.py $(wildcard ../disassembly/src/data/*/*.asm ../disassembly/src/data/*.asm ../disassembly/src/gfx/*/*.png ../disassembly/src/constants/*.asm)
	"$(PYTHON)" ../tools/export_ladx.py > export.log
LADXBG.DAT: LADX.DAT
	"$(PYTHON)" ../tools/export_ladx.py > export.log
hybrid/fixture.h: ../tools/export_hybrid.py LADX.DAT LADXBG.DAT | $(OUT)/.directory
	"$(PYTHON)" ../tools/export_hybrid.py
hybrid/lookup.s: hybrid/fixture.h
tilebench/fixture.h: ../tools/export_tilebench.py $(wildcard rooms/packs/*.RPK) | $(OUT)/.directory
	"$(PYTHON)" ../tools/export_tilebench.py
sprites/fixture.h: ../tools/export_sprites.py ../tools/export_tilebench.py $(wildcard rooms/packs/*.RPK) | $(OUT)/.directory
	"$(PYTHON)" ../tools/export_sprites.py
sprites/lookup.s: sprites/fixture.h
combat/assets.h: ../tools/hud_assets.py ../tools/export_combat.py ../tools/link_sprites.py $(wildcard rooms/packs/*.RPK) | $(OUT)/.directory
	"$(PYTHON)" ../tools/export_combat.py
.PHONY: FORCE
FORCE:
combat/options.h: FORCE | combat/.directory
	"$(PYTHON)" ../tools/make_support.py options $@ $(DIAGNOSTIC) $(CONTROLLER_NES)
combat/network-id.h: ../tools/network_compat.py ../network.h ../link.h ../coop.h ../combat.c ../opening.h ../objects.h ../intro.h ../save.h ../chat.h ../tiles.s combat/assets.h combat/intro.h combat/opening.h combat/sfx.h combat/options.h
	"$(PYTHON)" ../tools/network_compat.py
combat/lookup.s: combat/assets.h
boss/lookup.s: boss/boss.h
	"$(PYTHON)" ../tools/export_boss.py
boss/boss.h: ../tools/export_boss.py ../tools/export_sfx.py ../tools/render_sfx.c ../registers.c ../stream.c ../disassembly/src/code/entities/04_moldorm.asm combat/parts.h combat/dungeons.h | boss/.directory
	"$(PYTHON)" ../tools/export_boss.py
combat/dungeons.h: combat/opening.h ../tools/export_dungeons.py ../disassembly/src/data/chests/indoors_a.asm ../tools/pack_sprites.py ../disassembly/src/data/codepoint_to_tile.asm ../disassembly/src/text/dialog_2.asm ../disassembly/src/text/dialog_3.asm ../disassembly/src/text/dialog_dx.asm
	"$(PYTHON)" ../tools/export_dungeons.py
combat/audio.h: combat/dungeons.h ../tools/export_audio.py ../tools/export_music.py ../tools/link_sprites.py ../disassembly/src/code/game_over.asm ../disassembly/src/gfx/menus/save_menu.cgb.png ../disassembly/src/gfx/fonts/font.png ../disassembly/src/data/backgrounds/game_over.tilemap.encoded $(wildcard music/*.GBR)
	"$(PYTHON)" ../tools/export_audio.py
combat/objects.h: ../tools/export_objects.py combat/audio.h ../disassembly/src/data/objects/signpost_dialogs.asm $(wildcard ../disassembly/src/text/dialog_*.asm)
	"$(PYTHON)" ../tools/export_objects.py
combat/world.stamp: combat/opening.h combat/dungeons.h combat/audio.h combat/objects.h ../tools/pack_world.py
	"$(PYTHON)" ../tools/pack_world.py
combat/network-id.h: combat/world.stamp combat/dungeons.h
combat/parts.h: ../tools/pack_sprites.py ../disassembly/src/code/entities/18_magic_powder_sprinkle.asm ../disassembly/src/code/entities/bank3.asm ../disassembly/src/data/entities/health_groups.asm combat/world.stamp combat/assets.h
	"$(PYTHON)" ../tools/pack_sprites.py
combat/network-id.h: combat/parts.h
combat/cukeman.h: ../tools/export_cukeman.py combat/parts.h ../disassembly/src/text/dialog_dx.asm
	"$(PYTHON)" ../tools/export_cukeman.py
combat/network-id.h: combat/cukeman.h
combat/network-id.h: ../controls.h $(wildcard ../kernel/*.[chsS] ../kernel/petitfatfs/*.[ch] ../kernel/data/*.inc ../kernel/waves/*.inc)
combat/network-id.h: ../cache.h
combat/intro.h: ../tools/export_intro.py $(wildcard reference/*.png) | $(OUT)/.directory
	"$(PYTHON)" ../tools/export_intro.py
combat/opening.h: ../tools/action_assets.py ../tools/hud_assets.py ../tools/export_opening.py ../tools/compile_rooms.py combat/assets.h $(wildcard rooms/packs/*.RPK) $(wildcard ../disassembly/src/text/dialog_*.asm) ../assets/linksawakening.gbc | $(OUT)/.directory
	"$(PYTHON)" ../tools/export_opening.py
hideout/assets.h: ../tools/export_hideout.py ../tools/compile_rooms.py ../tools/pack_sprites.py combat/opening.h combat/parts.h ../assets/linksawakening.gbc $(wildcard ../disassembly/src/data/rooms/indoors_b.asm ../disassembly/src/code/entities/07_moblin_sword.asm ../disassembly/src/code/entities/15_moblin_king.asm ../disassembly/src/code/entities/05_bow_wow.asm ../disassembly/src/text/dialog_3.asm ../disassembly/src/text/dialog_4.asm)
	"$(PYTHON)" ../tools/export_hideout.py
bottle/assets.h: ../tools/export_bottle_spiked.py ../tools/export_bottle_button.py ../tools/export_bottle_south.py ../tools/export_bottle_mimic.py ../tools/export_bottle_east.py ../tools/export_bottle_north.py ../tools/export_bottle_west.py ../tools/export_bottle_grotto.py ../tools/export_bottle_stalfos.py ../tools/export_hideout.py combat/dungeons.h
	"$(PYTHON)" ../tools/export_bottle_grotto.py
	"$(PYTHON)" ../tools/export_bottle_stalfos.py --install
	"$(PYTHON)" ../tools/export_bottle_west.py --install
	"$(PYTHON)" ../tools/export_bottle_north.py --install
	"$(PYTHON)" ../tools/export_bottle_east.py --install
	"$(PYTHON)" ../tools/export_bottle_mimic.py --install
	"$(PYTHON)" ../tools/export_bottle_south.py --install
	"$(PYTHON)" ../tools/export_bottle_button.py --install
	"$(PYTHON)" ../tools/export_bottle_spiked.py --install
combat/BOTTLE.DAT: bottle/assets.h
	"$(PYTHON)" ../tools/make_support.py copy bottle/BOTTLE.DAT combat/BOTTLE.DAT
forest/assets.h: ../tools/export_forest_cave.py ../tools/export_hideout.py combat/opening.h combat/objects.h combat/world.stamp
	"$(PYTHON)" ../tools/export_forest_cave.py
combat/FOREST.DAT: forest/assets.h
	"$(PYTHON)" ../tools/make_support.py copy forest/FOREST.DAT combat/FOREST.DAT
bowwow/assets.h: ../tools/export_bowwow.py hideout/assets.h combat/parts.h combat/SFX.DAT
	"$(PYTHON)" ../tools/export_bowwow.py
combat/BOWWOW.DAT: bowwow/assets.h
	"$(PYTHON)" ../tools/export_bowwow.py
combat/HIDEOUT.DAT: hideout/assets.h
	"$(PYTHON)" ../tools/export_hideout.py
combat/sfx.h: ../tools/export_sfx.py ../tools/render_sfx.c ../registers.c ../stream.c ../assets/linksawakening.gbc | $(OUT)/.directory
	"$(PYTHON)" ../tools/export_sfx.py
foundation/gb_noise.c: ../tools/gen_gb_noise.py
	"$(PYTHON)" ../tools/gen_gb_noise.py
$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@
$(OUT)/$(GAME).hex: $(TARGET)
	$(OBJCOPY) -O ihex -R .eeprom $< $@
$(OUT)/$(GAME).eep: $(TARGET)
	$(OBJCOPY) -O ihex -j .eeprom --set-section-flags=.eeprom=alloc,load --change-section-lma .eeprom=0 --no-change-warnings $< $@
$(OUT)/$(GAME).bin: $(TARGET)
	$(OBJCOPY) -O binary -R .eeprom $< $@
$(OUT)/$(GAME).lss: $(TARGET)
	$(OBJDUMP) -d -z $< > $@
$(OUT)/$(GAME).sym: $(TARGET)
	$(NM) -n $< > $@
$(OUT)/$(GAME).uze: $(OUT)/$(GAME).bin ../tools/make_support.py
	"$(PYTHON)" ../tools/make_support.py pack $< $@ $(PROFILE)
size: $(TARGET)
	$(SIZE) -C --mcu=$(MCU) $(TARGET)
	"$(PYTHON)" ../tools/make_support.py size $(TARGET) "$(AVR_PREFIX)size" $(PROFILE)
assets: LADX.DAT LADXBG.DAT
rooms:
	"$(PYTHON)" ../tools/export_world.py
	"$(PYTHON)" ../tools/compile_rooms.py
	"$(PYTHON)" ../tools/inspect_rooms.py
music tilebench:
	$(MAKE) PROFILE=$@ all
test: all
ifeq ($(PROFILE),boss)
	"$(PYTHON)" ../tools/check_boss.py --stress --active-ai --all-pixels
else
	"$(PYTHON)" ../tools/emulator_test.py $(if $(filter game,$(PROFILE)),ladx,$(PROFILE))
endif
clean:
	"$(PYTHON)" ../tools/make_support.py clean $(OUT) $(GAME) $(notdir $(OBJECTS))
ifeq ($(filter clean,$(MAKECMDGOALS)),)
-include $(DEPS)
endif



# Embedded programs share the normal adventure's asset exports. Stage the
# prototype beside the release so building it never replaces the playable ROM.
.PHONY: tail-chain tail-chain-test
tail-chain:
	$(MAKE) PROFILE=combat CHAIN_IMAGE=1 OUT=chain-overworld all
	$(MAKE) PROFILE=combat CHAIN_IMAGE=2 OUT=chain-tail all
	$(MAKE) PROFILE=boss CHAIN_IMAGE=3 OUT=chain-boss all
	$(MAKE) PROFILE=combat CHAIN_IMAGE=4 OUT=chain-hideout all
	$(MAKE) PROFILE=combat CHAIN_IMAGE=5 OUT=chain-field all
	$(MAKE) PROFILE=combat CHAIN_IMAGE=6 OUT=chain-bottle all
	# Private images may export assets after the linked pair was compiled.
	# Match both online programs to the final runtime payload before packing.
	"$(PYTHON)" ../tools/network_compat.py
	$(MAKE) PROFILE=combat CHAIN_IMAGE=1 OUT=chain-overworld all
	$(MAKE) PROFILE=combat CHAIN_IMAGE=2 OUT=chain-tail all
	"$(PYTHON)" ../tools/make_support.py tail-chain combat chain-overworld chain-tail chain-boss chain-hideout chain-field chain-bottle "$(PACKROM)"
	"$(PYTHON)" ../tools/check_chain_bundle.py

tail-chain-test: tail-chain
	"$(PYTHON)" ../tools/check_tail_chain.py

ifneq ($(CHAIN_IMAGE),0)
all: $(PACKROM)
endif
