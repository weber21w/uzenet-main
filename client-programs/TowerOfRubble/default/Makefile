###############################################################################
# Tower of Rubble dual-ROM build
#
#   make        -> TOWRUB.uze and TOWRUBEX.uze
#   make base   -> TOWRUB.uze (MIDI only)
#   make ex     -> TOWRUBEX.uze (SD/SPI ADPCM + Uzenet UART)
###############################################################################

.NOTPARALLEL:

MCU = atmega644
CC = avr-gcc
UZEBOX_ROOT ?= $(if $(wildcard ../../../../uzebox-master/kernel),../../../../uzebox-master,$(HOME)/dev/uzebox-master)
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
PACKROM ?= $(UZEBIN_DIR)/packrom
UZENET_FIRMWARE ?= ../../../custom-firmware

ifeq ($(VARIANT),)

.PHONY: all base ex clean size validate host-test
all: base ex

validate:
	python3 ../tools/prepare_tor_pcm.py --project ..
	python3 ../tools/validate_title_map_asset.py --project ..
	python3 ../tools/validate_uze_size_safe.py

host-test:
	python3 ../tools/net_compat.py
	cc -O2 -g -Wall -Wextra -I.. -I$(UZENET_FIRMWARE)/client -I$(UZENET_FIRMWARE)/include \
		../tools/test_uzenet_endpoint.c \
		$(UZENET_FIRMWARE)/client/un_minimal.c \
		$(UZENET_FIRMWARE)/src/un_wire.c \
		$(UZENET_FIRMWARE)/src/un_endpoint.c \
		$(UZENET_FIRMWARE)/src/un_client.c \
		$(UZENET_FIRMWARE)/src/un_game.c \
		$(UZENET_FIRMWARE)/src/un_oob.c \
		$(UZENET_FIRMWARE)/src/un_pace.c \
		$(UZENET_FIRMWARE)/src/un_relay.c \
		$(UZENET_FIRMWARE)/src/un_scores.c \
		$(UZENET_FIRMWARE)/src/un_services.c \
		$(UZENET_FIRMWARE)/src/un_direct.c \
		$(UZENET_FIRMWARE)/src/un_session.c \
		-o _obj_/test_uzenet_endpoint
	./_obj_/test_uzenet_endpoint

base:
	$(MAKE) VARIANT=BASE build

ex:
	$(MAKE) VARIANT=EX build

size:
	$(MAKE) VARIANT=BASE size
	$(MAKE) VARIANT=EX size

clean:
	-rm -rf _obj_/BASE _obj_/EX generated_ex ../data/generated_pcm
	-rm -f ../data/generated/title-map.raw ../data/generated/title-map-layout.h
	-rm -f TOWRUB.elf TOWRUB.hex TOWRUB.eep TOWRUB.lss TOWRUB.map TOWRUB.uze
	-rm -f TOWRUBEX.elf TOWRUBEX.hex TOWRUBEX.eep TOWRUBEX.lss TOWRUBEX.map TOWRUBEX.uze
	-rm -f TOWERUBL.DAT

else

ifeq ($(VARIANT),BASE)
GAME = TOWRUB
INFO = ../gameinfo.properties
TOR_BUILD_EX = 0
else ifeq ($(VARIANT),EX)
GAME = TOWRUBEX
INFO = ../gameinfo-ex.properties
TOR_BUILD_EX = 1
else
$(error VARIANT must be BASE or EX)
endif

TARGET = $(GAME).elf
OBJDIR = _obj_/$(VARIANT)

COMMON = -mmcu=$(MCU)
KERNEL_OPTIONS = -DVIDEO_MODE=3 -DSCREEN_TILES_V=24 -DVRAM_TILES_H=30
KERNEL_OPTIONS += -DFIRST_RENDER_LINE=36 -DRAM_TILES_COUNT=31
KERNEL_OPTIONS += -DINTRO_LOGO=0 -DTRANSLUCENT_COLOR=0xC7
KERNEL_OPTIONS += -DMAP_COMPRESSION=1 -DMAX_SPRITES=8
KERNEL_OPTIONS += -DMUSIC_ENGINE=STREAM
KERNEL_OPTIONS += -DNO_EEPROM_FORMAT=1 -DTOR_BUILD_EX=$(TOR_BUILD_EX)

ifeq ($(VARIANT),BASE)
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC
else
# EX is back on the stable frame-bank custom mixer. The experimental
# scanline SPI-RAM mixer produced unrecognizable audio on hardware and pushed
# the ROM over the .UZE flash limit. This path keeps no MIDI channels, services
# audio from foreground WaitVsync(), and keeps UzeNet UART active.
KERNEL_OPTIONS += -DSOUND_MIXER=0 -DNO_CHANNELS=1
KERNEL_OPTIONS += -DUART=1
KERNEL_OPTIONS += -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=8
KERNEL_OPTIONS += -DRTLIST_ENABLE=0 -DSPRITES_VSYNC_PROCESS=0
endif

CFLAGS = $(COMMON) -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os
CFLAGS += -fsigned-char -ffunction-sections -fno-toplevel-reorder
CFLAGS += -fdata-sections -ffreestanding -fomit-frame-pointer
CFLAGS += -fmerge-all-constants -MMD -MP
CFLAGS += $(KERNEL_OPTIONS)
ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
INCLUDES = -I"$(KERNEL_DIR)" -I".."
ifeq ($(VARIANT),EX)
INCLUDES += -I"$(UZENET_FIRMWARE)/client" -I"$(UZENET_FIRMWARE)/include" -I"../../../uzenet-uzebox-client"
endif

LDFLAGS = $(COMMON) -Wl,-Map=$(GAME).map -Wl,-gc-sections

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

COMMON_OBJECTS = $(OBJDIR)/uzeboxVideoEngineCore.o
COMMON_OBJECTS += $(OBJDIR)/uzeboxCore.o
COMMON_OBJECTS += $(OBJDIR)/TowerOfRubble.o

LOGO_RESOURCES = ../data/inc/da-logo-f0.inc ../data/inc/da-logo-f1.inc
LOGO_RESOURCES += ../data/inc/da-logo-f2.inc ../data/inc/da-logo-f3.inc
LOGO_RESOURCES += ../data/inc/da-logo-f4.inc ../data/inc/da-logo-f5.inc
LOGO_RESOURCES += ../data/inc/da-logo-f6.inc

ifeq ($(VARIANT),BASE)
OBJECTS = $(COMMON_OBJECTS)
OBJECTS += $(OBJDIR)/uzeboxSoundEngine.o
OBJECTS += $(OBJDIR)/uzeboxSoundEngineCore.o
OBJECTS += $(OBJDIR)/uzeboxVideoEngine.o
RESOURCES = ../data/inc/tiles.inc ../data/inc/sprites.inc
RESOURCES += ../data/inc/music-compressed.inc
else
OBJECTS = $(COMMON_OBJECTS)
OBJECTS += $(OBJDIR)/soundMixerCustom.o
OBJECTS += $(OBJDIR)/uzeboxVideoEngineEx.o
OBJECTS += $(OBJDIR)/bootlib.o $(OBJDIR)/spiram.o
OBJECTS += $(OBJDIR)/spiram_adpcm.o
OBJECTS += $(OBJDIR)/un_minimal_avr.o
OBJECTS += $(OBJDIR)/uzenet.o
OBJECTS += $(OBJDIR)/tor_spiram_restore.o
RESOURCES = ../data/inc/tiles.inc ../data/inc/sprites.inc
RESOURCES += $(LOGO_RESOURCES) TOWERUBL.DAT
endif

.PHONY: build size audio-config
build: $(RESOURCES) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

$(OBJDIR):
	mkdir -p $@

../data/inc/tiles.inc: ../data/png/tiles.png ../data/xml/tiles.xml
	$(UZEBIN_DIR)/gconvert ../data/xml/tiles.xml

../data/inc/sprites.inc: ../data/png/sprites.png ../data/xml/sprites.xml
	$(UZEBIN_DIR)/gconvert ../data/xml/sprites.xml

../data/inc/da-logo-f0.inc: ../data/png/da-logo-f0.png ../data/xml/da-logo-f0.xml
	$(UZEBIN_DIR)/gconvert ../data/xml/da-logo-f0.xml
../data/inc/da-logo-f1.inc: ../data/png/da-logo-f1.png ../data/xml/da-logo-f1.xml
	$(UZEBIN_DIR)/gconvert ../data/xml/da-logo-f1.xml
../data/inc/da-logo-f2.inc: ../data/png/da-logo-f2.png ../data/xml/da-logo-f2.xml
	$(UZEBIN_DIR)/gconvert ../data/xml/da-logo-f2.xml
../data/inc/da-logo-f3.inc: ../data/png/da-logo-f3.png ../data/xml/da-logo-f3.xml
	$(UZEBIN_DIR)/gconvert ../data/xml/da-logo-f3.xml
../data/inc/da-logo-f4.inc: ../data/png/da-logo-f4.png ../data/xml/da-logo-f4.xml
	$(UZEBIN_DIR)/gconvert ../data/xml/da-logo-f4.xml
../data/inc/da-logo-f5.inc: ../data/png/da-logo-f5.png ../data/xml/da-logo-f5.xml
	$(UZEBIN_DIR)/gconvert ../data/xml/da-logo-f5.xml
../data/inc/da-logo-f6.inc: ../data/png/da-logo-f6.png ../data/xml/da-logo-f6.xml
	$(UZEBIN_DIR)/gconvert ../data/xml/da-logo-f6.xml

../data/music-uncompressed/title.inc: ../data/midi/title.mid
	mkdir -p ../data/music-uncompressed
	$(UZEBIN_DIR)/midiconv $< $@ -vmus_title

../data/music-uncompressed/level.inc: ../data/midi/level.mid
	mkdir -p ../data/music-uncompressed
	$(UZEBIN_DIR)/midiconv $< $@ -vmus_level

../data/inc/music-compressed.inc: ../data/music-uncompressed/title.inc ../data/music-uncompressed/level.inc
	$(UZEBIN_DIR)/mconvert ../data/music-compression.cfg

PADDED_PCM_STAMP = ../data/generated_pcm/.stamp

$(PADDED_PCM_STAMP): ../data/pcm/intro.raw ../data/pcm/title.raw ../data/pcm/map.raw
$(PADDED_PCM_STAMP): ../data/pcm/menu-click.raw ../data/pcm/menu-blip.raw ../tools/prepare_tor_pcm.py
	python3 ../tools/prepare_tor_pcm.py --project ..

TITLE_MAP_RAW = ../data/generated/title-map.raw
TITLE_MAP_LAYOUT = ../data/generated/title-map-layout.h

$(TITLE_MAP_RAW): ../data/inc/tiles.inc ../tools/build_title_map_raw.py
	python3 ../tools/build_title_map_raw.py --project ..

TOWERUBL.DAT: $(PADDED_PCM_STAMP) $(LOGO_RESOURCES) ../data/sd-resource-gen.cfg $(TITLE_MAP_RAW) ../tools/append_title_map.py
	-rm -f $@ $(TITLE_MAP_LAYOUT)
	$(UZEBIN_DIR)/dconvert ../data/sd-resource-gen.cfg
	python3 ../tools/append_title_map.py --dat $@ --title $(TITLE_MAP_RAW) --header $(TITLE_MAP_LAYOUT)

$(TITLE_MAP_LAYOUT): TOWERUBL.DAT
	@test -f $@

$(OBJDIR)/uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(OBJDIR)/uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(OBJDIR)/uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

generated_ex/uzeboxVideoEngine.c: $(KERNEL_DIR)/uzeboxVideoEngine.c
generated_ex/uzeboxVideoEngine.c: $(KERNEL_DIR)/videoMode3/videoMode3.c
generated_ex/uzeboxVideoEngine.c: ../tools/build_mode3_ex.py
	python3 ../tools/build_mode3_ex.py --kernel "$(KERNEL_DIR)" --output generated_ex

$(OBJDIR)/uzeboxVideoEngineEx.o: generated_ex/uzeboxVideoEngine.c | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(OBJDIR)/soundMixerCustom.o: ../customMixer/soundMixerCustom.s | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/bootlib.o: $(KERNEL_DIR)/bootlib.s | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/spiram.o: $(KERNEL_DIR)/spiram.s | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/spiram_adpcm.o: ../adpcmMixer/spiram_adpcm.c ../adpcmMixer/spiram_adpcm.h | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

../data/tor_net_compat.h: ../tools/net_compat.py ../TowerOfRubble.c ../TowerOfRubble.h ../player_part.c ../beam_part.c ../uzenet.c ../uzenet.h Makefile
	python3 ../tools/net_compat.py

$(OBJDIR)/un_minimal_avr.o: $(UZENET_FIRMWARE)/client/un_minimal_avr.S $(UZENET_FIRMWARE)/client/un_minimal.h | $(OBJDIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/uzenet.o: ../uzenet.c ../uzenet.h ../data/tor_net_compat.h | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@


$(OBJDIR)/TowerOfRubble.o: ../TowerOfRubble.c ../TowerOfRubble.h | $(OBJDIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ifeq ($(VARIANT),BASE)
$(OBJDIR)/TowerOfRubble.o: ../data/inc/music-compressed.inc
else
$(OBJDIR)/TowerOfRubble.o: ../adpcmMixer/spiram_adpcm.h $(TITLE_MAP_LAYOUT)
$(OBJDIR)/TowerOfRubble.o: ../mode3Ex/tor_spiram_restore.h
endif

$(OBJDIR)/tor_spiram_restore.o: ../mode3Ex/tor_spiram_restore.c ../mode3Ex/tor_spiram_restore.h | $(OBJDIR)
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
	$(PACKROM) $< $@ $(INFO)
ifeq ($(VARIANT),EX)
	python3 ../tools/bundle_uzfiles1.py --uze $@ --dat TOWERUBL.DAT
endif

size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

audio-config:
	@echo "VARIANT=$(VARIANT)"
	@echo "GAME=$(GAME)"
	@echo "TOR_BUILD_EX=$(TOR_BUILD_EX)"
	@echo "KERNEL_OPTIONS=$(KERNEL_OPTIONS)"

-include $(wildcard $(OBJDIR)/*.d)

endif
