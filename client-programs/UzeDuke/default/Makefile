###############################################################################
# UzeDuke - Uzebox Mode 23 wireframe FPS
###############################################################################

## General flags
PROJECT = UzeDuke

# Build one map at a time. Valid: E1M1, E1M2, E1M3, E3M8, MAP01, MAP07, MAP32, E1L1.
E3M8_WAD ?= ../iwads/DOOM.WAD
JAGUAR_WAD ?= ../iwads/doom_jaguar.wad
DUKE_GRP ?= ../iwads/DUKE3D.GRP
MAP ?= E1L1
ifeq ($(MAP),E1M1)
MAP_ID = 1
MAP_HEADER = ../maps/doom_map_e1m1.h
else ifeq ($(MAP),E1M2)
MAP_ID = 5
MAP_HEADER = ../maps/doom_map_e1m2.h
else ifeq ($(MAP),E1M3)
MAP_ID = 2
MAP_HEADER = ../maps/doom_map_e1m3.h
else ifeq ($(MAP),E3M8)
MAP_ID = 6
MAP_HEADER = ../maps/doom_map_e3m8.h
else ifeq ($(MAP),MAP01)
MAP_ID = 3
MAP_HEADER = ../maps/doom_map_map01.h
else ifeq ($(MAP),MAP07)
MAP_ID = 4
MAP_HEADER = ../maps/doom_map_map07.h
else ifeq ($(MAP),MAP32)
MAP_ID = 7
MAP_HEADER = ../maps/doom_map_map32.h
else ifeq ($(MAP),E1L1)
MAP_ID = 8
MAP_HEADER = ../maps/build_map_e1l1.h
else
$(error Unknown MAP='$(MAP)'; use E1M1, E1M2, E1M3, E3M8, MAP01, MAP07, MAP32, or E1L1)
endif

ifeq ($(MAP),E1L1)
GAME = UzeDuke
else
GAME = UzeDuke_$(MAP)
endif
GAMEOBJ = $(GAME).o
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO = ../gameinfo.properties
UZEBIN_DIR = ../../../bin/

## Kernel settings
KERNEL_DIR = ../../../kernel
# Pass 20 builds against a private shadow of the user's kernel so the project
# can install its pointer-flip Mode 23 without overwriting the global kernel.
SHADOW_KERNEL_DIR = obj/kernel_shadow
KERNEL_SHADOW_STAMP = $(SHADOW_KERNEL_DIR)/.uzeduke_mode23_pointerflip
ACTIVE_KERNEL_DIR = $(SHADOW_KERNEL_DIR)
KERNEL_OPTIONS = -DVIDEO_MODE=23 -DINTRO_LOGO=0 -DVM23_ENABLE_TEXT=0 \
                 -DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=0 \
                 -DUART=2 -DUART_RX_BUFFER_SIZE=32 -DUART_TX_BUFFER_SIZE=16 \
                 -DTRUE_RANDOM_GEN=1 -DCONTROLLERS_VSYNC_READ=0

## Keyboard is disabled by default. This removes keyboard.o, KeyboardPoll() and
## link chat from the active build/input path. Set KEYBOARD=1 only when testing
## keyboard support again.
KEYBOARD ?= 0
ifeq ($(KEYBOARD),1)
KERNEL_OPTIONS += -DWITH_KEYBOARD=1 -DWITH_LINK_CHAT=1
KEYBOARD_OBJECT = keyboard.o
KEYBOARD_DEP = ../keyboard.h
else
KERNEL_OPTIONS += -DWITH_KEYBOARD=0 -DWITH_LINK_CHAT=0
KEYBOARD_OBJECT =
KEYBOARD_DEP =
endif

## Presentation pacing only. Gameplay itself is fixed at 30 Hz.
## 2 = recommended 30 Hz presentation; 3 = ~20 Hz presentation.
## FRAME_TICKS=1 only redraws 30 Hz simulation states more often and wastes CPU.
FRAME_TICKS ?= 2

## Direct-link baud. 9600 remains the conservative default used by Catacombs.
## Both consoles must use the same value. LINK_BAUD=19200 is available for
## hardware comparison, but Pass 14 no longer depends on raising the baud rate.
LINK_BAUD ?= 9600
# Four input slots are sufficient for the current one-frame delayed 30 Hz link
# protocol and reduce the shared SerialLink/Network workspace by 40 bytes.
# Set LINK_RING=8 to restore the older, larger retry window for link testing.
LINK_RING ?= 4

## Visibility helpers. Both are cheap and can be disabled for comparison.
CROSSHAIR ?= 1
ENEMY_FLICKER ?= 1
SURFACE_STIPPLE ?= 0

## Pass 29 testing defaults to true solo play. BOTS=1 restores the existing
## one-to-three bot deathmatch code and title controls when needed again.
BOTS ?= 0

## Pass 43: the slower render-only BSP experiment is retired for E1L1.
## Keep the fast Pass 37/38 Build sector renderer as the only active path.

## Pass 31 gives the Duke renderer test target every implemented weapon and
## maximum ammo. Doom regression targets retain their normal starts unless
## TEST_LOADOUT=1 is requested explicitly.
ifeq ($(MAP),E1L1)
TEST_LOADOUT ?= 1
else
TEST_LOADOUT ?= 0
endif

## Classic teleport runtime support is available for later maps, but none of the
## four current deathmatch maps contains a standard Doom teleporter. Keep it off
## by default so these ROMs pay no runtime/flash cost for the feature.
TELEPORTS ?= 0

## Compact synthesized gameplay SFX. Music remains intentionally absent.
## SFX=0 compiles the SFX patch table and all TriggerFx calls out for timing/size A/B tests.
SFX ?= 1
ifeq ($(SFX),1)
KERNEL_OPTIONS += -DDOOM_ENABLE_SFX=1
SFX_OBJECT = UzeDukeSounds.o
else
KERNEL_OPTIONS += -DDOOM_ENABLE_SFX=0
SFX_OBJECT =
endif

## Compile/link options
COMMON = -mmcu=$(MCU)
INCLUDES = -I"$(ACTIVE_KERNEL_DIR)" -I"$(KERNEL_DIR)" -I".."

CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os
CFLAGS += -fsigned-char -ffunction-sections -fdata-sections
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS) -DDOOM_FRAME_TICKS=$(FRAME_TICKS) -DDOOM_MAP=$(MAP_ID) -DSERIAL_LINK_BAUD=$(LINK_BAUD)UL \
          -DDOOM_BLINK_CROSSHAIR=$(CROSSHAIR) -DDOOM_ENEMY_FLICKER=$(ENEMY_FLICKER) \
          -DDOOM_SURFACE_STIPPLE=$(SURFACE_STIPPLE) -DDOOM_ENABLE_TELEPORTS=$(TELEPORTS) \
          -DDOOM_ENABLE_BOTS=$(BOTS) -DDOOM_TEST_LOADOUT=$(TEST_LOADOUT) \
          -DDOOM_BUILD_RENDER_BSP=0 \
          -DSERIAL_INPUT_RING_SIZE=$(LINK_RING)

ASMFLAGS = $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map -Wl,-gc-sections

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o \
          uzeboxSoundEngineCore.o uzeboxVideoEngine.o $(GAMEOBJ) \
          SerialLink.o NetworkWorkspace.o $(KEYBOARD_OBJECT) $(SFX_OBJECT)
LINKONLYOBJECTS =
LIBDIRS =
LIBS =

.PHONY: all clean size check-size runtime-data reference-data e1m1 e1m2 e1m3 e3m8 map01 map07 map32 e1l1 maps jaguar-doom1-maps duke-e1l1-map
all: $(MAP_HEADER) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze


runtime-data:
	@echo "Runtime map headers are pre-generated under ../maps/."
	@echo "Use tools/gen_runtime_map.py for optimized E1M1 or tools/gen_iwad_map.py for other IWAD maps."

maps: e1m1 e1m2 e1m3 map01 map07 map32

# The bundled E1M1/E1M2/E1M3 headers are generated from the smaller Atari
# Jaguar Doom MAP01/MAP02/MAP03 geometry. The copyrighted IWAD itself is not
# bundled. Use this target only when regenerating those headers from your copy.
jaguar-doom1-maps:
	@test -f "$(JAGUAR_WAD)" || (echo "Jaguar Doom regeneration requires doom_jaguar.wad at ../iwads/doom_jaguar.wad or JAGUAR_WAD=/path/to/file.wad"; exit 1)
	python3 ../tools/gen_iwad_map.py --wad "$(JAGUAR_WAD)" --map MAP01 --display-name E1M1 --output ../maps/doom_map_e1m1.h
	python3 ../tools/gen_iwad_map.py --wad "$(JAGUAR_WAD)" --map MAP02 --display-name E1M2 --output ../maps/doom_map_e1m2.h
	python3 ../tools/gen_iwad_map.py --wad "$(JAGUAR_WAD)" --map MAP03 --display-name E1M3 --output ../maps/doom_map_e1m3.h

e1m1:
	$(MAKE) MAP=E1M1 all

e1m2:
	$(MAKE) MAP=E1M2 all

e1m3:
	$(MAKE) MAP=E1M3 all

e3m8:
	$(MAKE) MAP=E3M8 all

map01:
	$(MAKE) MAP=MAP01 all

map07:
	$(MAKE) MAP=MAP07 all

map32:
	$(MAKE) MAP=MAP32 all

e1l1:
	$(MAKE) MAP=E1L1 all

# Regenerate the compact static Build geometry from the user's Duke 3D GRP.
# The GRP and original .MAP are copyrighted inputs and are intentionally not bundled.
duke-e1l1-map:
	@test -f "$(DUKE_GRP)" || (echo "Duke E1L1 regeneration requires DUKE3D.GRP at ../iwads/DUKE3D.GRP or DUKE_GRP=/path/to/DUKE3D.GRP"; exit 1)
	python3 ../tools/gen_build_map.py --grp "$(DUKE_GRP)" --map E1L1.MAP --display-name E1L1 --output ../maps/build_map_e1l1.h

../maps/doom_map_e3m8.h: ../tools/gen_iwad_map.py
	@test -f "$(E3M8_WAD)" || (echo "E3M8 requires a registered/Ultimate Doom IWAD. Put DOOM.WAD at ../iwads/DOOM.WAD or set E3M8_WAD=/path/to/DOOM.WAD"; exit 1)
	python3 ../tools/gen_iwad_map.py --wad "$(E3M8_WAD)" --map E3M8 --output $@

reference-data:
	python3 ../tools/gen_reference_frames.py --source ../../doom-master --output ../doom_reference_frames.h

## Kernel
# Copy the complete kernel tree so quoted/nested includes keep their stock
# relative layout, then replace only videoMode23.s with our pointer-flip build.
$(KERNEL_SHADOW_STAMP): ../kernel_overrides/videoMode23/videoMode23.s ../tools/prepare_mode23_shadow.py
	@mkdir -p obj
	@python3 ../tools/prepare_mode23_shadow.py --kernel $(KERNEL_DIR) --shadow $(SHADOW_KERNEL_DIR) --asm ../kernel_overrides/videoMode23/videoMode23.s
	@touch $@

uzeboxVideoEngineCore.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $(ACTIVE_KERNEL_DIR)/uzeboxVideoEngineCore.s -o $@

uzeboxSoundEngineCore.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $(ACTIVE_KERNEL_DIR)/uzeboxSoundEngineCore.s -o $@

uzeboxCore.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c $(ACTIVE_KERNEL_DIR)/uzeboxCore.c -o $@

uzeboxSoundEngine.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c $(ACTIVE_KERNEL_DIR)/uzeboxSoundEngine.c -o $@

uzeboxVideoEngine.o: $(KERNEL_SHADOW_STAMP)
	$(CC) $(INCLUDES) $(CFLAGS) -c $(ACTIVE_KERNEL_DIR)/uzeboxVideoEngine.c -o $@

## Game
$(GAMEOBJ): $(KERNEL_SHADOW_STAMP) ../UzeDuke.c ../UzeDukeSounds.h ../doom_runtime_map.h $(MAP_HEADER) ../SerialLink.h $(KEYBOARD_DEP)
	$(CC) $(INCLUDES) $(CFLAGS) -c ../UzeDuke.c -o $@

SerialLink.o: $(KERNEL_SHADOW_STAMP) ../SerialLink.c ../SerialLink.h ../NetworkWorkspace.h
	$(CC) $(INCLUDES) $(CFLAGS) -c ../SerialLink.c -o $@

NetworkWorkspace.o: $(KERNEL_SHADOW_STAMP) ../NetworkWorkspace.c ../NetworkWorkspace.h
	$(CC) $(INCLUDES) $(CFLAGS) -c ../NetworkWorkspace.c -o $@

UzeDukeSounds.o: $(KERNEL_SHADOW_STAMP) ../UzeDukeSounds.c ../UzeDukeSounds.h
	$(CC) $(INCLUDES) $(CFLAGS) -c ../UzeDukeSounds.c -o $@

keyboard.o: $(KERNEL_SHADOW_STAMP) ../keyboard.c ../keyboard.h
	$(CC) $(INCLUDES) $(CFLAGS) -c ../keyboard.c -o $@

## Link / output
$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)
	@data=`avr-size -A $(TARGET) | awk '$$1==".data" || $$1==".bss" || $$1==".noinit" {s+=$$2} END {print s+0}'`; \
	 if [ $$data -gt 3584 ]; then echo "WARNING: static Data $$data leaves less than 512 bytes for AVR stack."; fi

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

PACKED_ROM_LIMIT ?= 61440

check-size: $(TARGET)
	@used=`avr-size -A $(TARGET) | awk '$$1==".text" || $$1==".data" || $$1==".bootloader" {s+=$$2} END {print s+0}'`; \
	 echo "Packed program bytes: $$used / $(PACKED_ROM_LIMIT)"; \
	 test $$used -le $(PACKED_ROM_LIMIT) || { echo "ERROR: $(GAME) uses $$used bytes; packed Uzebox limit is $(PACKED_ROM_LIMIT) bytes"; exit 1; }

%.uze: $(TARGET) check-size
	$(UZEBIN_DIR)packrom $(GAME).hex $@ $(INFO)

AVRSIZEFLAGS := -C --mcu=$(MCU) $(TARGET)

size: $(TARGET)
	@echo
	@avr-size $(AVRSIZEFLAGS)

clean:
	-rm -rf obj uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o \
	        uzeboxSoundEngineCore.o uzeboxVideoEngine.o SerialLink.o NetworkWorkspace.o keyboard.o UzeDukeSounds.o \
	        UzeDuke*.o UzeDuke*.elf UzeDuke*.hex UzeDuke*.eep UzeDuke*.lss UzeDuke*.map UzeDuke*.uze dep/*

-include $(shell mkdir -p dep 2>/dev/null) $(wildcard dep/*)
