PROJECT = UN_TEST
UZEBOX_ROOT ?= ../../../../uzebox-master
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
PACKROM ?= $(UZEBOX_ROOT)/bin/packrom
CC = avr-gcc
PYTHON ?= python3
MCU = atmega644
COMMON = ../UNTool
FIRMWARE ?= ../../../custom-firmware
INCLUDES = -I$(FIRMWARE)/include -I$(FIRMWARE)/client -I.. -I../../UNTool -I../../UNTool/assets -I$(KERNEL_DIR) -I$(KERNEL_DIR)/petitfatfs
OPTIONS = -DVIDEO_MODE=80 -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=16 -DM80_TILESET_SOURCE=\"esp_font.s\"
RIG_MIXER ?= MIXER_TYPE_NULL
OPTIONS += -DSPIRAM_RELAX_GUARD=1 -DSPIRAM_PROBE_REPORT=1 -DINTRO_LOGO=0 -DSOUND_MIXER=$(RIG_MIXER) -DMUSIC_VSYNC_PROCESS=0
OPTIONS += -DUART=3 -DSOUND_CHANNEL_5_ENABLE=0 -DUART_RX_BUFFER_SIZE=256 -DUART_TX_BUFFER_SIZE=32 -DCONTROLLERS_VSYNC_READ=1
OPTIONS += -DPF_USE_LSEEK=1 -DPF_USE_WRITE=1 $(EXTRA_OPTIONS)
# The null mixer needs a 56-cycle initial wait and four-cycle video CALLs.
# Keep legacy timing available only to reproduce the archived bench baseline.
TIMING ?= corrected
ifeq ($(TIMING),corrected)
OPTIONS += -DNULL_MIXER_SYNC0_WAIT=56 -DAUDIO_OUT_VSYNC_CYCLES=143 -DRIG_GUARD_SYNC_CALLS=1
else ifneq ($(TIMING),legacy)
$(error TIMING must be corrected or legacy)
endif
CFLAGS = -mmcu=$(MCU) -DF_CPU=28636363UL -std=gnu99 -Wall -Wextra -Os -flto -mcall-prologues -maccumulate-args
CFLAGS += -ffunction-sections -fdata-sections -ffreestanding -fomit-frame-pointer $(OPTIONS) $(INCLUDES) -MMD -MP
LDFLAGS = -mmcu=$(MCU) -flto -Os -mcall-prologues -maccumulate-args -Wl,--gc-sections,--relax,-Map=$(PROJECT).map $(EXTRA_LDFLAGS)
OBJECTS = UNTestRig.o rig.o network.o storage.o benchmark.o at_capture.o spi_probe.o diagnostics.o binary_uart.o un_wire.o un_minimal.o firmware.o platform_uart.o esp_rom.o diskio.o pff.o spiram.o
OBJECTS += uzeboxCore.o uzeboxVideoEngineCore.o uzeboxVideoEngine.o uzeboxSoundEngineCore.o

.PHONY: all clean host-test
all: $(PROJECT).UZE
$(PROJECT).elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $^ -o $@
	$(PYTHON) ../../UNTool/tools/verify_flash.py $@
	$(PYTHON) ../../UNTool/tools/verify_sram.py $@ --reserve 640
	$(PYTHON) ../../UNTool/tools/verify_spiram_timing.py $@
ifeq ($(TIMING),corrected)
	$(PYTHON) ../tools/verify_null_timing.py $@
endif
	avr-size -C --mcu=$(MCU) $@
$(PROJECT).hex: $(PROJECT).elf
	avr-objcopy -O ihex -R .eeprom $< $@
$(PROJECT)-base.uze: $(PROJECT).hex ../gameinfo.properties
	$(PACKROM) $< $@ ../gameinfo.properties
$(PROJECT).UZE: $(PROJECT).hex ../gameinfo.properties ../tools/package.py
	$(PYTHON) ../tools/package.py $< $@ --packrom $(PACKROM) --info ../gameinfo.properties
$(OBJECTS): ../default/Makefile
%.o: ../%.c
	$(CC) $(CFLAGS) -c $< -o $@
un_wire.o: $(FIRMWARE)/src/un_wire.c
	$(CC) $(CFLAGS) -c $< -o $@
un_minimal.o: $(FIRMWARE)/client/un_minimal_avr.S
	$(CC) $(CFLAGS) -c $< -o $@
platform_uart.o: ../../UNTool/platform_uart.c
	$(CC) $(CFLAGS) -c $< -o $@
esp_rom.o: ../../UNTool/esp_rom.c
	$(CC) $(CFLAGS) -c $< -o $@
diskio.o: ../../UNTool/platform_disk.c $(KERNEL_DIR)/petitfatfs/diskio.c
	$(CC) $(CFLAGS) -c $< -o $@
pff.o: $(KERNEL_DIR)/petitfatfs/pff.c
	$(CC) $(CFLAGS) -c $< -o $@
uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(CFLAGS) -c $< -o $@
uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(CFLAGS) -c $< -o $@
uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(CFLAGS) -c $< -o $@
uzeboxVideoEngineCore.o: ../video_core.s $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../../UNTool/assets/esp_font.s
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
host-test:
	sh ../tests/run.sh
clean:
	rm -f *.o *.d $(PROJECT).elf $(PROJECT).hex $(PROJECT).map $(PROJECT)-base.uze
-include $(wildcard *.d)
