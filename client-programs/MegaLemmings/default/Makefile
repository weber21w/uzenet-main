###############################################################################
# MegaLemmings Pass 77 - compact fixed-timing HUD + 591-level pack
###############################################################################

PROJECT = MegaLemmings
GAME = MEGALEMM
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO = ../gameinfo.properties

KERNEL_DIR = ../../../kernel
VIDEO_MODE_DIR = $(realpath ../videoModeBumble)
PACKROM ?= ../../../bin/packrom
MEGALEMMINGS_HCENTER_CYCLES ?= 112
MEGALEMMINGS_MOUSE_DEADZONE ?= 2
MEGALEMMINGS_HUD_HCENTER_CYCLES ?= 112
MEGALEMMINGS_TITLE_CROWD ?= 3

KERNEL_OPTIONS  = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=$(VIDEO_MODE_DIR)
KERNEL_OPTIONS += -DINTRO_LOGO=0 -DNO_FADER=1
KERNEL_OPTIONS += -DNO_EEPROM_FORMAT=1
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0 -DSNES_MOUSE=0
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DMUSIC_ENGINE=STREAM -DSTREAM_MUSIC_RAM=1 -DSONG_BUFFER_SIZE=16
KERNEL_OPTIONS += -DNO_PC_TREMOLO=1 -DNO_PC_SLIDE=1 -DNO_PC_LOOP=1
KERNEL_OPTIONS += -DNO_CHAN_EXPRESSION=1
# Small ordinary commands borrow six unused cable-state bytes. START borrows
# gameWork; RX still reserves the complete 13-byte ESP pause tail plus hardware.
KERNEL_OPTIONS += -DUM_UART_TX_SIZE=2 -DUM_UART_ARGS=0
# MegaLemmings uses only stock waves 2/3/4.  The bundled compact table stores
# those exact samples as wave IDs 0/1/2, preserving audio while avoiding the
# unused ~1.8 KiB of stock wavetable pages.
MEGALEMMINGS_WAVES := $(realpath ../megalemmings_waves.inc)
KERNEL_OPTIONS += -DMIXER_WAVES=\"$(MEGALEMMINGS_WAVES)\"
KERNEL_OPTIONS += -DMEGALEMMINGS_MOUSE_DEADZONE=$(MEGALEMMINGS_MOUSE_DEADZONE)
KERNEL_OPTIONS += -DDISPLAY_HCENTER_CYCLES=$(MEGALEMMINGS_HCENTER_CYCLES)
KERNEL_OPTIONS += -DHUD_HCENTER_CYCLES=$(MEGALEMMINGS_HUD_HCENTER_CYCLES)
KERNEL_OPTIONS += -DMEGALEMMINGS_TITLE_CROWD=$(MEGALEMMINGS_TITLE_CROWD)

COMMON = -mmcu=$(MCU)
# Share C prologues and keep large game helpers out of their callers. Assembly
# pixel/SPI timing remains explicitly scheduled and is audited after linking.
OPTIMIZATION ?= -Os -fno-ipa-sra -mcall-prologues -fno-reorder-functions
CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL
CFLAGS += $(OPTIMIZATION) -fsigned-char -ffunction-sections -fdata-sections -flto
CFLAGS += -fno-toplevel-reorder -MMD -MP $(KERNEL_OPTIONS)
ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -flto -Wl,-Map=$(GAME).map -Wl,-gc-sections -Wl,--relax
# Bootloader5 occupies the top 4 KiB. Fail the link instead of letting PackRom
# silently discard code/data past 0xf000 (notably the SPI address helper).
LDFLAGS += -Wl,--defsym=__TEXT_REGION_LENGTH__=61440

INCLUDES = -I"$(KERNEL_DIR)" -I".." -I"../videoModeBumble" -I"../network/v4" -I"obj"

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

KERNEL_OBJECTS = \
	obj/uzeboxVideoEngineCore.o \
	obj/uzeboxCore.o \
	obj/uzeboxSoundEngine.o \
	obj/world_early.o \
	obj/uzeboxSoundEngineCore.o \
	obj/uzeboxVideoEngine.o \
	obj/spiram.o \
	obj/un_minimal_avr.o \
	obj/un_uart_avr.o \
	obj/bootstream.o

GAME_NAMES = main game link world input framebuffer video datafile levels font hud hud_tiles progress audio
GAME_OBJECTS = $(addprefix obj/,$(addsuffix .o,$(GAME_NAMES))) obj/world_critical.o
# Small workers fill otherwise-unused audio-table alignment space.
OBJECTS = $(KERNEL_OBJECTS) $(GAME_OBJECTS)
all: verify-tree $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

obj:
	mkdir -p obj

obj/network_compat.h: ../tools/prepare_network.py $(KERNEL_DIR)/uzeboxVideoEngineCore.s $(wildcard ../*.c ../*.h ../*.s ../network/* ../network/v4/* ../videoModeBumble/*) MEGALEMM.DAT | obj
	python3 ../tools/prepare_network.py $(KERNEL_DIR) obj

obj/link.o: obj/network_compat.h

obj/uzeboxVideoEngineCore.o: obj/network_compat.h | obj
	$(CC) $(INCLUDES) $(ASMFLAGS) -c obj/uzeboxVideoEngineCore.s -o $@
obj/un_minimal_avr.o: ../network/v4/un_minimal_avr.S | obj
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
obj/un_uart_avr.o: ../network/v4/un_uart_avr.c | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
obj/uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s | obj
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
obj/spiram_relax_safe.s: $(KERNEL_DIR)/spiram.s ../tools/make_spiram_relax_safe.py | obj
	python3 ../tools/make_spiram_relax_safe.py $< $@

obj/spiram.o: obj/spiram_relax_safe.s | obj
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
obj/bootstream.o: ../bootstream.s | obj
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
obj/world_critical.o: ../world_critical.s | obj
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
obj/world_early.o: ../world_early.s | obj
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
obj/uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c | obj
	# NO_EEPROM_FORMAT intentionally compiles FormatEeprom2() to a no-op; its
	# API parameters are consequently unused in the shared kernel source.
	$(CC) $(INCLUDES) $(CFLAGS) -Wno-unused-parameter -c $< -o $@
obj/uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
obj/uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
obj/audio.o: ../audio.c ../music_data.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
obj/%.o: ../%.c | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@
%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0
%.lss: $(TARGET)
	avr-objdump -h -S $< > $@
%.uze: %.hex $(INFO) prepare-data
	$(PACKROM) $< $@ $(INFO)

verify-tree:
	@test -f "$(KERNEL_DIR)/uzeboxVideoEngineCore.s" || { echo "ERROR: place MegaLemmings under uzebox/demos/"; exit 1; }
	@test -f "$(KERNEL_DIR)/spiram.s" || { echo "ERROR: SPI-RAM kernel support is required"; exit 1; }
	@test -f "../videoModeBumble/videoModeBumblecore.s" || { echo "ERROR: bundled Bumble video mode is missing"; exit 1; }

prepare-data:
	@test -f "MEGALEMM.DAT" || { echo "ERROR: MEGALEMM.DAT level dependency is missing from default/"; exit 1; }
	@python3 ../tools/verify_level_pack.py MEGALEMM.DAT
	@python3 ../tools/verify_music_pack.py MEGALEMM.DAT

music-data:
	@python3 ../tools/build_music_pack.py --data MEGALEMM.DAT
	@python3 ../tools/verify_music_pack.py MEGALEMM.DAT

size: $(TARGET)
	@echo
	avr-size -C --mcu=$(MCU) $(TARGET)
	@used=`avr-size -A $(TARGET) | awk '$$1==".data" || $$1==".bss" || $$1==".noinit" {n+=$$2} END{print n+0}'`; \
	 free=$$((4096-used)); \
	 echo "Static SRAM: $$used bytes; stack/headroom ceiling: $$free bytes"; \
	 if test $$free -lt 420; then echo "WARNING: less than 420 bytes remain for stack."; fi

ram-report: $(TARGET)
	@avr-nm -S --size-sort -r $(TARGET) | awk '$$3 ~ /^[bBdD]$$/ {print}' | head -30

.PHONY: all size clean verify-tree prepare-data music-data ram-report
clean:
	-rm -rf obj $(GAME).elf $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).map $(GAME).uze

-include $(wildcard obj/*.d)
