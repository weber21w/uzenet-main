.DEFAULT_GOAL := all
GAME = ColumnsNet
MCU = atmega644
CC = avr-gcc
UZEBOX_ROOT ?= ../../../../uzebox-master
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin
UZENET_FIRMWARE ?= ../../../custom-firmware
OPTS = -DCOLUMNS_NET=1 -DVIDEO_MODE=3 -DINTRO_LOGO=0 -DRAM_TILES_COUNT=34 \
 -DMAX_SPRITES=0 -DSPRITES_AUTO_PROCESS=0 -DRTLIST_ENABLE=0 -DRT_ALIGNED=0 \
 -DSCREEN_TILES_V=26 -DFIRST_RENDER_LINE=36 -DCONTROLLERS_VSYNC_READ=1 -DSNES_MOUSE=0 \
 -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=1 -DINCLUDE_DEFAULT_WAVES=1 \
 -DPF_USE_LSEEK=1 -DMUSIC_ENGINE=STREAM -DSTREAM_MUSIC_RAM=1 -DSONG_BUFFER_SIZE=24 -DSONG_SPEED=1 -DSTREAM_MUSIC_DEBUG=1 \
 -DMIXER_WAVES='"data/sound/sounds.inc"' -DUN_MINIMAL_STREAM_EXTENSIONS=1 -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=8
CFLAGS = -mmcu=$(MCU) -Os -g -std=gnu99 -fgnu89-inline -fsigned-char -Wall -ffunction-sections -fdata-sections -fno-common -fno-toplevel-reorder -DF_CPU=28636360UL $(OPTS)
INCLUDES = -I$(KERNEL_DIR)/petitfatfs -I$(KERNEL_DIR) -I.. -I$(UZENET_FIRMWARE)/client -I$(UZENET_FIRMWARE)/include
OBJ = $(addprefix net/,$(addsuffix .o,main columns_network columns_netplay columns_uart columns_music pff diskio spiram uzeboxCore uzeboxVideoEngine uzeboxSoundEngine uzeboxVideoEngineCore uzeboxSoundEngineCore un_minimal_avr))
all: $(GAME).uze COLUNET.UZE size
.PHONY: FORCE
net/options: FORCE | net
	@printf '%s\n' '$(CFLAGS) $(INCLUDES)' > $@.tmp
	@cmp -s $@.tmp $@ || cp $@.tmp $@
	@rm -f $@.tmp
$(OBJ): net/options
net:
	mkdir -p $@
net/%.o: ../%.c | net
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
net/%.o: $(KERNEL_DIR)/%.c | net
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
net/%.o: $(KERNEL_DIR)/%.s | net
	$(CC) $(INCLUDES) $(CFLAGS) -x assembler-with-cpp -MMD -MP -c $< -o $@
net/uzeboxSoundEngineCore.o: ../network_kernel/uzeboxSoundEngineCore.s ../network_kernel/soundMixerInline.s | net
	$(CC) $(INCLUDES) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
net/un_minimal_avr.o: $(UZENET_FIRMWARE)/client/un_minimal_avr.S | net
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
../data/columns_net_compat.h: ../tools/net_compat.py $(wildcard ../*.h ../*.c ../data/graphics/*.txt ../data/graphics/*.inc ../data/sound/*.inc ../network_kernel/*.s) network.mk
	python3 ../tools/net_compat.py
net/columns_network.o: ../data/columns_net_compat.h
$(GAME).elf: $(OBJ)
	$(CC) -mmcu=$(MCU) -Wl,--gc-sections,-Map=$(GAME).map -T $(KERNEL_DIR)/uzebox_linkscript.x $^ -o $@
$(GAME).hex: $(GAME).elf
	avr-objcopy -O ihex -R .eeprom $< $@
$(GAME).uze: $(GAME).hex ../gameinfo.properties ../data/columns_music.bin
	$(UZEBIN_DIR)/packrom $< $@ ../gameinfo.properties
size: $(GAME).elf
	avr-size -C --mcu=$(MCU) $<
	python3 ../tools/check_size.py $<
.PHONY: all size
-include $(wildcard net/*.d)

net/pff.o: $(KERNEL_DIR)/petitfatfs/pff.c | net
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
net/diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c | net
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
mconvert: ../tools/mconvert.c
	cc -O2 $< -o $@
../data/columns_music.bin: mconvert ../data/sound/columns_mconvert.cfg ../data/sound/song0.inc ../data/sound/song1.inc
	./mconvert ../data/sound/columns_mconvert.cfg
../data/columns_music_layout.h: ../data/columns_music.bin ../tools/music_layout.py
	python3 ../tools/music_layout.py
net/columns_music.o: ../data/columns_music_layout.h
COLUNET.UZE: $(GAME).uze
	cp $< $@

