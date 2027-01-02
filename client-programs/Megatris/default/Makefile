.DEFAULT_GOAL := all
NET ?= 1
UZEBOX_ROOT ?= ../../../../uzebox-master
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin
UZENET_FIRMWARE ?= ../../../custom-firmware
CC = avr-gcc
MCU = atmega644
ifeq ($(NET),1)
GAME = MegatrisNet
BUILD = net
EXTRA = mt_network mt_netplay un_minimal_avr
INFO = ../gameinfo_net.properties
CPU_OPTIONS = -mcall-prologues -flto
NET_OPTIONS = -DUN_MINIMAL_STREAM_EXTENSIONS=1 -DUN_MINIMAL_SNAPSHOT_RX=0 -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=8
else
GAME = MegatrisOffline
BUILD = offline
INFO = ../gameinfo.properties
CPU_OPTIONS = -mcall-prologues -flto
endif
AUDIO_OPTIONS = -DMEGATRIS_COMPACT_AUDIO=1 -DMIXER_WAVES='"data/offline-waves.inc"'
OPTS = -DMEGATRIS_NET=$(NET) -DAI_TRAINER=0 -DVIDEO_MODE=1 -DINTRO_LOGO=0 -DMODE1_FAST_VSYNC=1 -DMAP_COMPRESSION=1 -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0 -DMUSIC_ENGINE=STREAM -DSTREAM_MUSIC_RAM=0 -DSONG_SPEED=0 $(NET_OPTIONS)
CFLAGS = -mmcu=$(MCU) -Os -g -std=gnu99 -fsigned-char -Wall -ffunction-sections -fdata-sections -fno-common -fno-toplevel-reorder -DF_CPU=28636360UL $(OPTS) $(CPU_OPTIONS) $(AUDIO_OPTIONS)
INCLUDES = -I$(KERNEL_DIR) -I.. -I$(UZENET_FIRMWARE)/client -I$(UZENET_FIRMWARE)/include
OBJ = $(addprefix $(BUILD)/,$(addsuffix .o,Megatris $(EXTRA) uzeboxCore uzeboxVideoEngine uzeboxSoundEngine uzeboxVideoEngineCore uzeboxSoundEngineCore))
all: $(GAME).uze size
ifeq ($(NET),1)
all: MEGATRIS.UZE
MEGATRIS.UZE: $(GAME).uze
	cp $< $@
endif
.PHONY: all size FORCE
$(BUILD):
	mkdir -p $@
$(BUILD)/options: FORCE | $(BUILD)
	@printf '%s\n' '$(CFLAGS) $(INCLUDES)' > $@.tmp
	@cmp -s $@.tmp $@ || cp $@.tmp $@
	@rm -f $@.tmp
$(OBJ): $(BUILD)/options
$(BUILD)/Megatris.o: ../data/graphics.inc ../data/music/generated/music-compressed.inc
../data/offline-audio.stamp: ../tools/compact_audio.py ../tools/recover_music_midi0.py ../Megatris.c ../mt_game.inc ../data/patches.inc ../data/music/generated/music-compressed.inc $(KERNEL_DIR)/data/sounds.inc
	python3 ../tools/compact_audio.py --kernel $(KERNEL_DIR)
	touch $@
../data/offline-patches.inc ../data/offline-waves.inc ../data/offline-audio.json: ../data/offline-audio.stamp
	@test -f $@ || python3 ../tools/compact_audio.py --kernel $(KERNEL_DIR)
$(BUILD)/Megatris.o: ../data/offline-patches.inc
$(BUILD)/uzeboxSoundEngineCore.o: ../data/offline-waves.inc
../data/graphics.inc: ../data/graphics.png ../data/gconvert.xml ../tools/append_restore_rows.py
	$(MAKE) -f legacy.mk graphics
../data/music/generated/music-compressed.inc: $(wildcard ../data/music/source/*.mid) ../data/music/music-compression.cfg
	$(MAKE) -f legacy.mk music
$(BUILD)/%.o: ../%.c | $(BUILD)
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
$(BUILD)/%.o: $(KERNEL_DIR)/%.c | $(BUILD)
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
$(BUILD)/%.o: $(KERNEL_DIR)/%.s | $(BUILD)
	$(CC) $(INCLUDES) $(CFLAGS) -x assembler-with-cpp -MMD -MP -c $< -o $@
ifeq ($(NET),1)
../data/compact-graphics.inc: ../tools/compact_graphics.py ../data/graphics.inc ../data/fonts.pic.inc ../Megatris.c ../mt_game.inc
	python3 ../tools/compact_graphics.py
net/Megatris.o: ../data/compact-graphics.inc
net/uzeboxVideoEngineCore.o: ../network_kernel/uzeboxVideoEngineCore.s ../network_kernel/videoMode1.s | net
	$(CC) $(INCLUDES) $(CFLAGS) -x assembler-with-cpp -MMD -MP -c $< -o $@
net/uzeboxSoundEngineCore.o: ../network_kernel/uzeboxSoundEngineCore.s ../network_kernel/soundMixerInline.s | net
	$(CC) $(INCLUDES) $(CFLAGS) -x assembler-with-cpp -MMD -MP -c $< -o $@
net/un_minimal_avr.o: $(UZENET_FIRMWARE)/client/un_minimal_avr.S | net
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
../data/mt_net_compat.h: FORCE ../data/graphics.inc ../data/music/generated/music-compressed.inc
	python3 ../tools/net_compat.py
net/mt_network.o: ../data/mt_net_compat.h
endif
$(GAME).elf: $(OBJ)
	$(CC) -mmcu=$(MCU) -Os $(CPU_OPTIONS) -Wl,--gc-sections,--relax,-Map=$(GAME).map $^ -o $@
$(GAME).hex: $(GAME).elf
	avr-objcopy -O ihex -R .eeprom $< $@
$(GAME).uze: $(GAME).hex $(INFO)
	python3 ../tools/check_size.py $(GAME).elf
	$(UZEBIN_DIR)/packrom $< $@ $(INFO)
size: $(GAME).elf
	avr-size -C --mcu=$(MCU) $<
	python3 ../tools/check_size.py $<
-include $(wildcard $(BUILD)/*.d)
