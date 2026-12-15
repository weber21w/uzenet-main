.DEFAULT_GOAL := all
PROJECT := QuadraPong
MCU := atmega644
UZEBOX_ROOT ?= ../../../../uzebox-master
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin
FIRMWARE_DIR ?= ../../../custom-firmware
BOOT_DIR ?= ../../../uzenet-uzebox-client
CC := avr-gcc
OPTIONS := -DVIDEO_MODE=3 -DINTRO_LOGO=0 -DSCREEN_TILES_V=24 -DFIRST_RENDER_LINE=38
OPTIONS += -DMAX_SPRITES=4 -DRAM_TILES_COUNT=24 -DRESOLUTION_EXT=1 -DVRAM_TILES_H=32 -DRTLIST_ENABLE=0
OPTIONS += -DUART=3 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16
OPTIONS += -DSOUND_MIXER=MIXER_TYPE_NULL -DAUDIO_OUT_HSYNC_CYCLES=208 -DAUDIO_OUT_VSYNC_CYCLES=141 -DNO_CHANNELS=1 -DSOUND_CHANNEL_5_ENABLE=0 -DNO_EEPROM_FORMAT=1
OPTIONS += -DCONTROLLERS_VSYNC_READ=0 -DTRANSLUCENT_COLOR=0xC7
CPPFLAGS := -I$(KERNEL_DIR) -I$(FIRMWARE_DIR)/client -I$(FIRMWARE_DIR)/include -I$(BOOT_DIR) $(OPTIONS) -DF_CPU=28636360UL
CFLAGS := -mmcu=$(MCU) -Os -g -std=gnu99 -Wall -Wextra -fsigned-char -ffunction-sections -fdata-sections -fstack-usage -MMD -MP
LDFLAGS := -mmcu=$(MCU) -Wl,--gc-sections,-Map=$(PROJECT).map
OBJECTS := uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o AudioMixer.o Sound.o spiram.o mmc.o QuadraPong.o Controls.o Flight.o Uzenet.o un_minimal_avr.o uzenet_boot_client.o uzenet_uzebox_platform.o
.PHONY: all clean size assets check
all: $(PROJECT).uze size
assets: ../data/graphics.inc ../data/network_compat.h ../data/payload.bin ../data/audio.inc
../data/audio.inc ../data/audio.bin &: ../tools/build_audio.py
	python3 ../tools/build_audio.py
Sound.o: ../Sound.c ../Sound.h ../data/audio.inc
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
AudioMixer.o: ../AudioMixer.S
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
../data/graphics.inc ../data/network_compat.h ../data/payload.bin &: ../tools/build_assets.py ../data/tiles.inc ../data/audio.bin ../Sound.c ../Sound.h ../AudioMixer.S ../QuadraPong.c ../QuadraPong.h ../Arena.h ../Uzenet.c ../Uzenet.h ../Authority.inc ../Controls.c ../Controls.h ../Flight.c ../Flight.h
	python3 ../tools/build_assets.py
QuadraPong.o: ../QuadraPong.c ../data/graphics.inc
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
Controls.o: ../Controls.c ../Controls.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
Flight.o: ../Flight.c ../Flight.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
Uzenet.o: ../Uzenet.c ../data/network_compat.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
uzenet_boot_client.o: $(BOOT_DIR)/uzenet_boot_client.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
uzenet_uzebox_platform.o: $(BOOT_DIR)/uzenet_uzebox_platform.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
un_minimal_avr.o: $(FIRMWARE_DIR)/client/un_minimal_avr.S
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
%.o: $(KERNEL_DIR)/%.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -Wno-unused-parameter -c $< -o $@
%.o: $(KERNEL_DIR)/%.s
	$(CC) $(CPPFLAGS) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
$(PROJECT).elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $^ -o $@
$(PROJECT).hex: $(PROJECT).elf
	avr-objcopy -O ihex -R .eeprom $< $@
$(PROJECT).uze: $(PROJECT).hex ../gameinfo.properties ../data/payload.bin
	$(UZEBIN_DIR)/packrom $< $@ ../gameinfo.properties
	python3 ../tools/check_rom.py $@ $(PROJECT).elf
size: $(PROJECT).elf
	avr-size -C --mcu=$(MCU) $<
check: all
	python3 ../tests/run_tests.py
clean:
	rm -f $(OBJECTS) *.d $(PROJECT).elf $(PROJECT).hex $(PROJECT).map $(PROJECT).uze
-include $(wildcard *.d)

.PHONY: avr-fixture
avr-fixture: tests/authority-avr.uze
# Diagnostic image only; the normal downloadable cartridge remains QuadraPong.uze.
tests/authority-avr.o: ../tests/test_avr.c ../QuadraPong.c ../QuadraPong.h ../data/graphics.inc
	mkdir -p tests
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
tests/authority-avr.elf: tests/authority-avr.o $(filter-out QuadraPong.o,$(OBJECTS))
	$(CC) -mmcu=$(MCU) -Wl,--gc-sections $^ -o $@
tests/authority-avr.hex: tests/authority-avr.elf
	avr-objcopy -O ihex -R .eeprom $< $@
tests/authority-avr.uze: tests/authority-avr.hex ../data/payload.bin
	$(UZEBIN_DIR)/packrom $< $@ ../gameinfo.properties
