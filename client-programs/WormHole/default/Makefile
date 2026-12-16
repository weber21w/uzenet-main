## UzeWormhole - normal Uzebox build
.DEFAULT_GOAL := all
PROJECT = WormHole
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc
INFO = ../gameinfo.properties
# Also support the server repository's client-programs/WormHole layout.
UZEBOX_ROOT ?= $(if $(wildcard ../../../kernel/uzebox.h),$(abspath ../../..),$(abspath ../../../../uzebox-master))
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin

## Kernel
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel

# Minimal kernel configuration for the protocol/transport integration ROM.
# UzeNet-ready ESP8266 modules boot at 9600; the application raises UART_CUR
# to 115200 for rendezvous/Transit.  RX is deliberately 256 bytes.
KERNEL_OPTIONS = -DVIDEO_MODE=5 -DTILE_WIDTH=8 -DINTRO_LOGO=0 -DMAX_SPRITES=0 -DRAM_TILES_COUNT=0
KERNEL_OPTIONS += -DSCREEN_TILES_V=10 -DVRAM_TILES_V=10 -DSPRITES_AUTO_PROCESS=0
KERNEL_OPTIONS += -DUART=3 -DUART_RX_BUFFER_SIZE=256 -DUART_TX_BUFFER_SIZE=32
KERNEL_OPTIONS += -DSOUND_MIXER=2 -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DTRUE_RANDOM_GEN=1 -DTRUE_RANDOM_GEN_BYTES=32
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0

DEMO_OPTIONS = -D_FS_READONLY=0 -D_FS_MINIMIZE=1 -DUW_CRYPTO_WORKSPACE -DUW_EXTERNAL_STORE
COMMON = -mmcu=$(MCU)

CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char
CFLAGS += -ffunction-sections -fdata-sections -ffreestanding -fomit-frame-pointer
# Keeping loop invariants local reduces AVR register pressure and flash size.
CFLAGS += -mcall-prologues -fstack-usage -flto -fno-move-loop-invariants
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS) $(DEMO_OPTIONS)

ASMFLAGS = $(COMMON) $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON) -Os -flto -mcall-prologues -fno-move-loop-invariants
LDFLAGS += -Wl,-Map=$(PROJECT).map
LDFLAGS += -Wl,--gc-sections

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

CORE_OBJECTS = \
	uw_sha256.o uw_hkdf.o uw_entropy.o uw_ed25519.o uw_spake2.o \
	uw_secretbox.o uw_wormhole_crypto.o uw_websocket.o uw_rendezvous.o \
	uw_mailbox_handshake.o uw_transit.o uw_filexfer.o uw_filexfer_session.o

UZENET_OBJECTS = \
	uzenet_boot_client.o uzenet_uzebox_platform.o uzenet_wormhole_transport.o \
	uzenet_wormhole_client.o uzenet_wormhole_transit.o \
	uzenet_wormhole_filexfer.o uzenet_wormhole_file_session.o

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o \
	soundMixerNull.o ff.o mmc.o spiram.o uw_store_avr.o uw_store_json.o uw_mailbox_store.o $(PROJECT).o $(CORE_OBJECTS) $(UZENET_OBJECTS)

INCLUDES = -I"$(KERNEL_DIR)" -I".."

.DELETE_ON_ERROR:
.PHONY: all clean size host-test
$(OBJECTS): Makefile

all: $(TARGET) $(PROJECT).hex $(PROJECT).eep $(PROJECT).lss $(PROJECT).uze size

# Patch only a generated local copy; shared kernel files stay untouched.
build/uzeboxVideoEngineCore.s: $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../tools/prepare_kernel.py
	@mkdir -p build
	python3 ../tools/prepare_kernel.py $< $@

uzeboxVideoEngineCore.o: build/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerNull.o: $(KERNEL_DIR)/soundMixerNull.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

build/ff.c: $(KERNEL_DIR)/fatfs/ff.c ../tools/prepare_fatfs.py ../tools/fatfs_reserve.inc
	@mkdir -p build
	python3 ../tools/prepare_fatfs.py $< $@

ff.o: build/ff.c
	$(CC) $(INCLUDES) -I$(KERNEL_DIR)/fatfs $(CFLAGS) -fno-strict-aliasing -c $< -o $@

build/mmc.c: $(KERNEL_DIR)/fatfs/mmc.c ../tools/prepare_sd.py
	@mkdir -p build
	python3 ../tools/prepare_sd.py $< $@

mmc.o: build/mmc.c
	$(CC) $(INCLUDES) -I$(KERNEL_DIR)/fatfs $(CFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(PROJECT).o: ../$(PROJECT).c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

%.o: ../%.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

$(PROJECT).uze: $(PROJECT).hex $(INFO) ../assets/payload.bin ../tools/check_rom.py
	$(UZEBIN_DIR)/packrom $(PROJECT).hex $@ $(INFO)
	python3 ../tools/check_rom.py $@ $(TARGET)

size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

host-test:
	$(MAKE) -C ../tests test

clean:
	-rm -rf $(OBJECTS) $(PROJECT).elf $(PROJECT).hex $(PROJECT).eep \
		$(PROJECT).lss $(PROJECT).map $(PROJECT).uze *.su dep/*
	-rm -rf build

-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
