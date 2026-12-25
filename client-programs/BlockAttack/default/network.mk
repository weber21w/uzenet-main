.DEFAULT_GOAL := all
GAME = BlockAttackNet
MCU = atmega644
CC = avr-gcc
UZEBOX_ROOT ?= ../../../../uzebox-master
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin
UZENET_FIRMWARE ?= ../../../custom-firmware
OPTS = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=blockattackMode20 \
 -DBA_STOCK_MODE3=0 -DBA_MODE3_CURSOR_SPRITES=0 -DBA_EXPERIMENTAL_SPLIT_SCROLL=1 \
 -DINTRO_LOGO=0 -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0 \
 -DTRUE_RANDOM_GEN=1 -DINCLUDE_DEFAULT_WAVES=1 -DMIXER_WAVES='"blockattack_waves.inc"' \
 -DBA_ENABLE_SOUND=1 -DBA_ENABLE_MUSIC=1 -DNO_PC_TREMOLO=1 -DNO_PC_SLIDE=1 \
 -DNO_PC_LOOP=1 -DNO_CHAN_EXPRESSION=1 -DBA_ENABLE_MOUSE=1 -DCONTROLLERS_VSYNC_READ=0 \
 -DBA_HOT_CLEAR_O2=1 -DBA_ENABLE_AI=0 -DBA_ENABLE_NETPLAY=1 -DBA_ROOM=1 \
 -DUN_MINIMAL_STREAM_EXTENSIONS=1 -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=8
LTO ?= 1
CFLAGS = -mmcu=$(MCU) -mrelax -Os $(if $(filter 1,$(LTO)),-flto -mcall-prologues) -fomit-frame-pointer -fmerge-all-constants -g -std=gnu99 -fgnu89-inline -fsigned-char -Wall -ffunction-sections -fdata-sections -fno-toplevel-reorder -DF_CPU=28636360UL $(OPTS)
LDFLAGS = -mmcu=$(MCU) -mrelax -Os $(if $(filter 1,$(LTO)),-flto -mcall-prologues) -ffunction-sections -fdata-sections -Wl,--gc-sections,--relax,-Map=$(GAME).map -T $(KERNEL_DIR)/uzebox_linkscript.x
INCLUDES = -I$(KERNEL_DIR) -I../kernel_patch -I.. -I../data -I$(UZENET_FIRMWARE)/client -I$(UZENET_FIRMWARE)/include
OBJ = $(addprefix net/,$(addsuffix .o,uzeboxSoundEngineCore un_minimal_avr uzeboxVideoEngineCore main ba_network ba_async ba_uzenet ba_input_device ba_game ba_particles ba_render ba_video ba_menu ba_sound blockattack_tiles uzeboxCore uzeboxVideoEngine uzeboxSoundEngine))
all: $(GAME).uze size
.PHONY: FORCE all size
net/options: FORCE | net
	@printf '%s\n' '$(CFLAGS) $(INCLUDES)' > $@.tmp
	@cmp -s $@.tmp $@ || cp $@.tmp $@
	@rm -f $@.tmp
$(OBJ): net/options
net:
	mkdir -p $@
net/%.o: ../%.c | net
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
net/%.o: ../data/%.c | net
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
net/%.o: $(KERNEL_DIR)/%.c | net
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
net/%.o: $(KERNEL_DIR)/%.s | net
	$(CC) $(INCLUDES) $(CFLAGS) -x assembler-with-cpp -MMD -MP -c $< -o $@
net/uzeboxSoundEngineCore.o: ../network_kernel/uzeboxSoundEngineCore.s ../network_kernel/soundMixerInline.s | net
	$(CC) $(INCLUDES) $(CFLAGS) -x assembler-with-cpp -MMD -MP -c $< -o $@
net/un_minimal_avr.o: $(UZENET_FIRMWARE)/client/un_minimal_avr.S $(UZENET_FIRMWARE)/client/un_minimal.h | net
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
../data/ba_net_compat.h: FORCE
	python3 ../tools/net_compat.py
net/ba_network.o: ../data/ba_net_compat.h
$(GAME).elf: $(OBJ)
	$(CC) $(LDFLAGS) $^ -o $@
$(GAME).hex: $(GAME).elf
	avr-objcopy -O ihex -R .eeprom $< $@
$(GAME).uze: $(GAME).hex ../gameinfo_net.properties | size
	$(UZEBIN_DIR)/packrom $< $@ ../gameinfo_net.properties
size: $(GAME).elf
	avr-size $<
	python3 ../tools/check_size.py $<
-include $(wildcard net/*.d)
