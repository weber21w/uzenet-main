.DEFAULT_GOAL := all
PROJECT := WarLords
MCU := atmega644
UZEBOX_ROOT ?= ../../../../uzebox-master
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin
UZENET_ROOT ?= ../../..
FIRMWARE_DIR ?= ../vendor/uzenet/custom-firmware
BOOT_DIR ?= ../vendor/uzenet/uzenet-uzebox-client
CC := avr-gcc
OPTIONS := -DVIDEO_MODE=3 -DINTRO_LOGO=0 -DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=0
OPTIONS += -DRAM_TILES_COUNT=32 -DMAX_SPRITES=8 -DTRANSLUCENT_COLOR=0xC6
OPTIONS += -DSCREEN_TILES_V=26 -DFIRST_RENDER_LINE=33 -DCONTROLLERS_VSYNC_READ=0
OPTIONS += -DWL_WITH_NETWORK -DUART=3 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16
OPTIONS += -DNO_EEPROM_FORMAT=1 -DFORMAT_EEPROM=0
CPPFLAGS := -I$(KERNEL_DIR) -I$(FIRMWARE_DIR)/client -I$(FIRMWARE_DIR)/include -I$(BOOT_DIR) $(OPTIONS) -DF_CPU=28636360UL
CFLAGS := -mmcu=$(MCU) -Os -g -std=gnu99 -Wall -Wextra -fsigned-char -ffunction-sections -fdata-sections -fstack-usage -MMD -MP
LDFLAGS := -mmcu=$(MCU) -Wl,--gc-sections,-Map=$(PROJECT).map
OBJECTS := uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o WarLords.o Game.o Controls.o Assets.o Flight.o Authority.o Uzenet.o spiram.o mmc.o un_minimal_avr.o uzenet_boot_client.o uzenet_uzebox_platform.o
.PHONY: all clean check assets
# Configuration changes invalidate the kernel as well as game objects.
$(OBJECTS): Makefile
all: $(PROJECT).uze
../data/fort_index.inc: ../tools/build_fort_index.py ../data/field-tiles.inc
	python3 ../tools/build_fort_index.py
Assets.o: ../data/fort_index.inc
assets:
	$(UZEBIN_DIR)/gconvert ../resources/title-tiles.xml
	$(UZEBIN_DIR)/gconvert ../resources/field-tiles.xml
	$(UZEBIN_DIR)/gconvert ../resources/sprite-tiles.xml
../data/network_compat.h ../data/payload.bin &: ../tools/package_assets.py ../data/fort_index.inc ../Authority.c ../Authority.h ../Flight.c ../Flight.h ../Uzenet.c ../Uzenet.h ../WarLords.c ../WarLords.h ../Game.c ../Controls.c ../Controls.h ../Assets.c ../Assets.h ../data/field-tiles.inc ../data/sprite-tiles.inc ../data/title-tiles.inc
	python3 ../tools/package_assets.py
Uzenet.o: ../Uzenet.c ../data/network_compat.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
un_minimal_avr.o: $(FIRMWARE_DIR)/client/un_minimal_avr.S
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
uzenet_boot_client.o: $(BOOT_DIR)/uzenet_boot_client.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
uzenet_uzebox_platform.o: $(BOOT_DIR)/uzenet_uzebox_platform.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
%.o: ../%.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
WarLords.o: ../WarLords.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
Game.o: ../Game.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
Controls.o: ../Controls.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
Assets.o: ../Assets.c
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
check: all
	python3 ../tests/run_tests.py --firmware $(FIRMWARE_DIR)
clean:
	rm -f $(OBJECTS) *.d *.su warlords_sound_core.s warlords_mixer.s $(PROJECT).elf $(PROJECT).hex $(PROJECT).map $(PROJECT).uze
-include $(wildcard *.d)
