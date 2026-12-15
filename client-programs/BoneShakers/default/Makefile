###############################################################################
# Makefile for the project BoneShakers
###############################################################################

## General Flags
PROJECT = BoneShakers
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc
INFO=../gameinfo.properties

## Kernel settings
KERNEL_DIR = ../../../kernel
UZEBIN_DIR = ../../../bin
KERNEL_OPTIONS  = -DVIDEO_MODE=22 -DINTRO_LOGO=0
# Keep the SRAM-saving inline mixer, but compile the sound core from a local
# generated shadow.  tools/patch_mode22_inline_mixer.py fixes the stock UART=2
# path so it returns with r1=0, which Mode 22 requires between repeated scanlines.
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0
# This game has no music/SFX calls. Keep the scanline mixer/UART, and omit
# the unused music sequencer so online play fits below the bootloader.
KERNEL_OPTIONS += -DMUSIC_VSYNC_PROCESS=0
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16

# Mixer configurations are ABI-incompatible, so changing this marker forces all
# kernel/game objects to rebuild even when a release is copied over old .o files.
BUILD_CONFIG_STAMP = .boneshakers-config-online-uart2-mode22fix-v25
SOUND_SHADOW_DIR = obj/kernel_shadow
SOUND_SHADOW_STAMP = $(SOUND_SHADOW_DIR)/.mode22-inline-uart2-ready


## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fno-toplevel-reorder
CFLAGS += -mcall-prologues -mrelax
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)


## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2
# Relax C calls while preserving the exact raster/audio instruction timing.
ASMFLAGS += -Wa,-mno-link-relax

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(PROJECT).map
LDFLAGS += -Wl,-gc-sections 
LDFLAGS += -mrelax -Wl,--defsym=__TEXT_REGION_LENGTH__=61440


## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings


## Objects that must be built in order to link
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o spiram.o NetworkWorkspace.o SerialLink.o BoneNet.o un_minimal_avr.o $(PROJECT).o

## Objects explicitly added by the user
LINKONLYOBJECTS = 

## Include Directories
INCLUDES = -I"$(KERNEL_DIR)" 

## Resources
#RESOURCES = ../data/graphics.inc

## Build
all: $(RESOURCES) $(TARGET) $(PROJECT).hex $(PROJECT).eep $(PROJECT).lss $(PROJECT).uze size

## Rebuild graphics resources
../data/graphics.inc: ../resources/graphics.xml
	$(UZEBIN_DIR)/gconvert ../resources/graphics.xml

$(BUILD_CONFIG_STAMP):
	@rm -f .boneshakers-config-*
	@touch $@

## Compile Kernel files
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

$(SOUND_SHADOW_STAMP): $(KERNEL_DIR)/uzeboxSoundEngineCore.s $(KERNEL_DIR)/soundMixerInline.s ../tools/patch_mode22_inline_mixer.py Makefile $(BUILD_CONFIG_STAMP)
	@mkdir -p $(SOUND_SHADOW_DIR)
	python3 ../tools/patch_mode22_inline_mixer.py --kernel-dir $(KERNEL_DIR) --output $(SOUND_SHADOW_DIR)

uzeboxSoundEngineCore.o: $(SOUND_SHADOW_STAMP) Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) -I"$(SOUND_SHADOW_DIR)" $(ASMFLAGS) -c $(SOUND_SHADOW_DIR)/uzeboxSoundEngineCore.s -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

spiram.o: $(KERNEL_DIR)/spiram.s $(DIRS) Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

NetworkWorkspace.o: ../NetworkWorkspace.c Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

SerialLink.o: ../SerialLink.c Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

BoneNet.o: ../BoneNet.c ../BoneNet.h ../BoneNetCompat.h Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

un_minimal_avr.o: ../vendor/uzenet/un_minimal_avr.S Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

.PHONY: net-compat-force
../BoneNetCompat.h: net-compat-force
	python3 ../tools/net_compat.py

## Compile game sources
$(PROJECT).o: ../$(PROJECT).c ../$(PROJECT).h ../TrackData.inc ../RacerViews.inc ../BattleData.inc Makefile $(BUILD_CONFIG_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

## Regenerate authored track/texture tables and generated racer views.
tracks:
	python3 ../tools/generate_tracks.py

racer-views:
	python3 ../tools/generate_racer_views.py

battle-arenas:
	python3 ../tools/generate_battle_arenas.py

assets: tracks racer-views battle-arenas

##Link
$(TARGET): $(OBJECTS)
	 $(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS)  $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

# All assets are linked into flash. A tiny build manifest is concatenated by
# packrom as the dependency, which also pads the ROM to the SD payload offset.
# Only BoneShakers.uze is deployed; neither intermediate is a runtime file.
network-build.dat: ../BoneNetCompat.h ../tools/package_rom.py
	python3 ../tools/package_rom.py manifest $@

gameinfo-online.properties: $(INFO) network-build.dat ../tools/package_rom.py
	python3 ../tools/package_rom.py info $(INFO) $@

$(PROJECT).uze: $(PROJECT).hex gameinfo-online.properties ../tools/package_rom.py
	$(UZEBIN_DIR)/packrom $(PROJECT).hex $@ gameinfo-online.properties
	python3 ../tools/package_rom.py verify $@

test: ../BoneNetCompat.h
	python3 ../tests/test_bone_net.py
	python3 ../tests/test_gameplay_net.py
	
UNAME := $(shell sh -c 'uname -s 2>/dev/null || echo not')
AVRSIZEFLAGS := -A ${TARGET}
ifneq (,$(findstring MINGW,$(UNAME)))
AVRSIZEFLAGS := -C --mcu=${MCU} ${TARGET}
endif

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}

## Clean target
.PHONY: clean tracks racer-views battle-arenas assets test
clean:
	-rm -rf $(OBJECTS) $(PROJECT).* dep/* *.uze .boneshakers-config-* obj network-build.dat gameinfo-online.properties


## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
