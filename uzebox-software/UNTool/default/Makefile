## UNTool Uzebox build
PROJECT = UN_TOOL
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc
INFO = ../gameinfo.properties
UZEBIN_DIR = ../../../bin

## Kernel settings
KERNEL_DIR = ../../../kernel

KERNEL_OPTIONS = -DVIDEO_MODE=80 -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24
KERNEL_OPTIONS += -DINTRO_LOGO=0
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=32
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=1
KERNEL_OPTIONS += -DPF_USE_LSEEK=1 -DPF_USE_WRITE=0

## Options common to compile, link, and assembly rules
COMMON = -mmcu=$(MCU)

CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636363UL
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections
CFLAGS += -mcall-prologues -ffreestanding -fomit-frame-pointer
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)

ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(PROJECT).map
LDFLAGS += -Wl,-gc-sections
LDFLAGS += -Wl,--relax

HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

## Kernel, Petit FatFs, and UNTool objects
OBJECTS = \
	uzeboxVideoEngineCore.o \
	uzeboxCore.o \
	uzeboxSoundEngine.o \
	uzeboxSoundEngineCore.o \
	uzeboxVideoEngine.o \
	spiram.o \
	pff.o \
	diskio.o \
	UNTool.o \
	platform_uart.o \
	platform_sd.o \
	esp_cfg.o \
	esp_hw.o \
	esp_flash_layout.o \
	esp_at_cmd.o \
	esp_at_escape.o \
	esp_sysflash.o \
	esp_wifi_scan.o \
	esp_rom.o \
	esp_validate.o \
	esp_recovery.o \
	ui_log.o \
	input_text.o \
	uzenet_config.o \
	uzenet_ca.o \
	uzenet_enroll.o \
	uzenet_cert.o \
	uzenet_assoc.o

INCLUDES = -I"$(KERNEL_DIR)" -I"$(KERNEL_DIR)/petitfatfs"
SRAM_RESERVE ?= 512

all: check-tree $(TARGET) $(PROJECT).hex $(PROJECT).eep $(PROJECT).lss $(PROJECT).UZE size check-sram

.PHONY: check-tree
check-tree:
	@test -f "$(KERNEL_DIR)/uzeboxCore.c" || { \
		echo "ERROR: put UNTool at demos/UNTool and run make from demos/UNTool/default"; \
		exit 1; \
	}
	@test -f "$(KERNEL_DIR)/petitfatfs/pff.h" || { \
		echo "ERROR: missing $(KERNEL_DIR)/petitfatfs/pff.h"; \
		exit 1; \
	}
	@test -f "$(KERNEL_DIR)/petitfatfs/pff.c" || { \
		echo "ERROR: missing $(KERNEL_DIR)/petitfatfs/pff.c"; \
		exit 1; \
	}
	@test -f "$(KERNEL_DIR)/petitfatfs/diskio.c" || { \
		echo "ERROR: missing $(KERNEL_DIR)/petitfatfs/diskio.c"; \
		exit 1; \
	}
	@test -x "$(UZEBIN_DIR)/packrom" || { \
		echo "ERROR: missing executable $(UZEBIN_DIR)/packrom"; \
		exit 1; \
	}

## Compile Uzebox kernel files
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

## Compile Petit FatFs from the kernel's actual directory
pff.o: $(KERNEL_DIR)/petitfatfs/pff.c $(KERNEL_DIR)/petitfatfs/pff.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c $(KERNEL_DIR)/petitfatfs/diskio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

## Compile UNTool sources from the parent directory
UNTool.o: ../UNTool.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

platform_uart.o: ../platform_uart.c ../platform_uart.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

platform_sd.o: ../platform_sd.c ../platform_sd.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_cfg.o: ../esp_cfg.c ../esp_cfg.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_hw.o: ../esp_hw.c ../esp_hw.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_flash_layout.o: ../esp_flash_layout.c ../esp_flash_layout.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_at_cmd.o: ../esp_at_cmd.c ../esp_at_cmd.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_at_escape.o: ../esp_at_escape.c ../esp_at_escape.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_sysflash.o: ../esp_sysflash.c ../esp_sysflash.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_wifi_scan.o: ../esp_wifi_scan.c ../esp_wifi_scan.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_rom.o: ../esp_rom.c ../esp_rom.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_validate.o: ../esp_validate.c ../esp_validate.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_recovery.o: ../esp_recovery.c ../esp_recovery.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ui_log.o: ../ui_log.c ../ui_log.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

input_text.o: ../input_text.c ../input_text.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_config.o: ../uzenet_config.c ../uzenet_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_ca.o: ../uzenet_ca.c ../uzenet_ca.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_enroll.o: ../uzenet_enroll.c ../uzenet_enroll.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_cert.o: ../uzenet_cert.c ../uzenet_cert.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_assoc.o: ../uzenet_assoc.c ../uzenet_assoc.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

## Link and package
$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.UZE: %.hex $(INFO) ../icon.raw
	$(UZEBIN_DIR)/packrom $< $@ $(INFO)

.PHONY: size
size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

.PHONY: check-sram
check-sram: $(TARGET)
	python3 ../tools/verify_sram.py $(TARGET) --reserve $(SRAM_RESERVE)

ESPAT23_DEP ?= /var/lib/uzenet/firmware/esp8266/esp-at-2.3.0.0/ESPAT23.DEP

.PHONY: firmware-dependency
firmware-dependency:
	@test -n "$(ESPAT23_FACTORY)" || { echo "ERROR: set ESPAT23_FACTORY=/path/to/factory_WROOM-02.bin"; exit 1; }
	python3 ../tools/build_firmware_dependency.py "$(ESPAT23_FACTORY)" ESPAT23.DEP

.PHONY: sd-release
sd-release: $(PROJECT).UZE
	@test -n "$(UZCA)" || { echo "ERROR: set UZCA=/etc/uzenet/enrollment/UZCA.BIN"; exit 1; }
	@test -f "$(ESPAT23_DEP)" || { echo "ERROR: missing $(ESPAT23_DEP); run sudo uzenet-firmware sync or set ESPAT23_DEP=/path/to/ESPAT23.DEP"; exit 1; }
	python3 ../tools/build_sd_release.py --uze $(PROJECT).UZE --ca "$(UZCA)" --firmware-dependency "$(ESPAT23_DEP)" --output UNTool-SD

.PHONY: host-test
host-test:
	sh ../tests/run_host_tests.sh

.PHONY: clean
clean:
	-rm -rf $(OBJECTS) $(PROJECT).* dep/*

-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
