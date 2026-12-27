###############################################################################
# KittyBros - run make from this default/ directory, like other Uzebox demos.
###############################################################################
# Only the explicit rules below may build sources; Windows folds .S/.s case.
.SUFFIXES:
GAME = KittyBros
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
OBJCOPY = avr-objcopy
OBJDUMP = avr-objdump
SIZE = avr-size
KERNEL_DIR ?= ../../../kernel
PACKROM ?= ../../../tools/packrom/packrom
INFO = ../gameinfo.properties
UZENET_FIRMWARE ?= ../vendor/uzenet
PYTHON ?= python
SPRITE_PARITY_ONLY ?= 0

KERNEL_OPTIONS = -DVIDEO_MODE=13 -DINTRO_LOGO=0 -DSOUND_MIXER=1 -DMUSIC_VSYNC_PROCESS=0 -DSOUND_CHANNEL_5_ENABLE=1
KERNEL_OPTIONS += -DSCROLLING=0 -DEXTENDED_PALETTE=1 -DVRAM_TILES_H=30 -DSCREEN_TILES_V=26 -DVRAM_TILES_V=26 -DFIRST_RENDER_LINE=28 -DRAM_TILES_COUNT=56 -DMAX_SPRITES=0
KERNEL_OPTIONS += -DSPRITES_AUTO_PROCESS=0 -DKITTY_NETWORK=1 -DUART=2 -DUART_RX_BUFFER_SIZE=32 -DUART_TX_BUFFER_SIZE=8
KERNEL_OPTIONS += -DKITTY_SPRITE_PARITY_ONLY=$(SPRITE_PARITY_ONLY)
COMMON = -mmcu=$(MCU)
CFLAGS = $(COMMON) -std=gnu99 -Os -Wall -Wextra -DF_CPU=28636360UL -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder
CFLAGS += $(KERNEL_OPTIONS) -I.. -I"$(KERNEL_DIR)" -include ../kitty_mode13/config.h -MMD -MP
CFLAGS += -I"$(UZENET_FIRMWARE)/client" -I"$(UZENET_FIRMWARE)/include"
LDFLAGS = $(COMMON) -Wl,--gc-sections,-Map=$(GAME).map -T $(KERNEL_DIR)/uzebox_linkscript.x
# Music sequencing is disabled; link only the inline wavetable/noise/PCM mixer assembly.
OBJECTS = KittyBros.o uzeboxCore.o uzeboxVideoEngine.o uzeboxVideoEngineCore.o uzeboxSoundEngineCore.o
OBJECTS += kitty_network.o kitty_drop.o kitty_roster.o kitty_link.o un_pad.o un_minimal_avr.o

.PHONY: all clean size rom check-layout check-compat
all: check-layout $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size
rom: $(GAME).uze size
check-layout: $(TARGET)
	$(PYTHON) ../tools/check_mode13_layout.py
check-compat:
	$(PYTHON) ../tests/test_net_compat.py

KittyBros.o: ../KittyBros.c ../kitty_snapshot.h ../kitty_bot.h ../game.h ../kitty_view.h ../kitty_audio.h ../data/cat_pcm.inc ../data/tiles.inc ../data/net_compat.h Makefile
	$(CC) $(CFLAGS) -fstack-usage -MF $(@:.o=.d) -c $< -o $@
kitty_network.o: ../kitty_network.c ../kitty_drop.h ../kitty_network.h ../kitty_transport.h ../kitty_link.h ../data/net_compat.h Makefile
	$(CC) $(CFLAGS) -fstack-usage -MF $(@:.o=.d) -c $< -o $@
kitty_roster.o: ../kitty_roster.c ../kitty_roster.h ../kitty_transport.h Makefile
	$(CC) $(CFLAGS) -fstack-usage -MF $(@:.o=.d) -c $< -o $@
kitty_drop.o: ../kitty_drop.c ../kitty_drop.h ../kitty_network.h ../kitty_transport.h Makefile
	$(CC) $(CFLAGS) -fstack-usage -MF $(@:.o=.d) -c $< -o $@
kitty_link.o: ../kitty_link.c ../kitty_link.h ../kitty_transport.h ../data/net_compat.h Makefile
	$(CC) $(CFLAGS) -fstack-usage -MF $(@:.o=.d) -c $< -o $@
kitty_sound_core.s: $(KERNEL_DIR)/uzeboxSoundEngineCore.s ../kitty_mode13/soundMixerInline.s ../kitty_mode13/SOUND_SOURCE.json ../tools/prepare_sound_core.py
	$(PYTHON) ../tools/prepare_sound_core.py "$(KERNEL_DIR)/uzeboxSoundEngineCore.s" $@
kitty_sound_mixer.s: kitty_sound_core.s
	$(PYTHON) ../tools/prepare_sound_core.py "$(KERNEL_DIR)/uzeboxSoundEngineCore.s" kitty_sound_core.s
uzeboxSoundEngineCore.o: kitty_sound_core.s kitty_sound_mixer.s Makefile
	$(CC) $(CFLAGS) -MF $(@:.o=.d) -x assembler-with-cpp -c $< -o $@
un_pad.o: $(UZENET_FIRMWARE)/client/un_pad.c Makefile
	$(CC) $(CFLAGS) -MF $(@:.o=.d) -c $< -o $@
un_minimal_avr.o: $(UZENET_FIRMWARE)/client/un_minimal_avr.S Makefile
	$(CC) $(CFLAGS) -MF $(@:.o=.d) -x assembler-with-cpp -c $< -o $@
../data/net_compat.h: ../kitty_roster.c ../kitty_roster.h ../kitty_drop.c ../kitty_drop.h ../kitty_snapshot.h ../kitty_bot.h ../kitty_link.c ../kitty_link.h ../kitty_transport.h ../kitty_audio.h ../data/cat_pcm.inc ../tools/generate_net_compat.py ../game.h ../KittyBros.c ../kitty_view.h ../kitty_network.c ../kitty_network.h ../data/tiles.inc ../kitty_mode13/video.c ../kitty_mode13/video.h ../kitty_mode13/core.s ../kitty_mode13/config.h ../kitty_mode13/span_avr.h ../kitty_mode13/soundMixerInline.s ../kitty_mode13/SOUND_SOURCE.json ../tools/prepare_sound_core.py $(wildcard ../vendor/uzenet/client/* ../vendor/uzenet/include/* ../vendor/uzenet/src/*)
	$(PYTHON) ../tools/generate_net_compat.py
../data/tiles.inc: ../tools/generate_assets.py ../kitty_mode13/paletteTable.h ../game.h
	$(PYTHON) ../tools/generate_assets.py
../data/cat_pcm.inc: ../tools/generate_cat_audio.py
	$(PYTHON) ../tools/generate_cat_audio.py
%.o: $(KERNEL_DIR)/%.c Makefile
	$(CC) $(CFLAGS) -MF $(@:.o=.d) -c $< -o $@
%.o: $(KERNEL_DIR)/%.s Makefile
	$(CC) $(CFLAGS) -MF $(@:.o=.d) -x assembler-with-cpp -c $< -o $@

$(TARGET): $(OBJECTS) Makefile
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@
$(GAME).hex: $(TARGET)
	$(OBJCOPY) -O ihex -R .eeprom $< $@
$(GAME).eep: $(TARGET)
	$(OBJCOPY) -O ihex -j .eeprom --set-section-flags=.eeprom=alloc,load --change-section-lma .eeprom=0 --no-change-warnings $< $@
$(GAME).lss: $(TARGET)
	$(OBJDUMP) -h -S $< > $@
$(GAME).uze: $(GAME).hex $(INFO) ../tools/package_assets.py | check-layout check-compat
	$(PYTHON) ../tools/package_assets.py .
	$(PACKROM) $(GAME).hex $@ $(GAME).properties
	$(PYTHON) ../tools/package_assets.py . --verify

size: $(TARGET)
	$(SIZE) -C --mcu=$(MCU) $<
clean:
	$(RM) $(OBJECTS) $(OBJECTS:.o=.d) $(GAME).elf $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze $(GAME).map $(GAME).assets.bin $(GAME).properties
	$(RM) kitty_sound_core.s kitty_sound_mixer.s

-include $(OBJECTS:.o=.d)
