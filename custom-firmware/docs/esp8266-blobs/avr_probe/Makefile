# ATmega644 Uzebox ESP8266 Blob PA7/GPIO0 Timing & High-Baud UART0 Probe
PROJECT = ESP_PROBE
MCU     = atmega644
TARGET  = $(PROJECT).elf

UZEBOX_ROOT ?= ../../../../uzebox-master
KERNEL_DIR  ?= $(UZEBOX_ROOT)/kernel
FONT_DIR    ?= $(UZEBOX_ROOT)/demos/tutorial
PACKROM     ?= $(UZEBOX_ROOT)/bin/packrom
INFO        ?= gameinfo.properties

# Prefer avr-gcc 7.3 if present, otherwise system avr-gcc
AVR_GCC_73 := $(firstword $(wildcard $(HOME)/toolchains/avr-gcc-7.3/bin/avr-gcc $(HOME)/.local/share/joust-dev/avr/bin/avr-gcc))
AVR_CC     ?= $(if $(AVR_GCC_73),$(AVR_GCC_73),avr-gcc)
AVR_BIN    := $(if $(findstring /,$(AVR_CC)),$(dir $(AVR_CC)),)
CC          = $(AVR_CC)
OBJCOPY     = $(AVR_BIN)avr-objcopy
SIZE        = $(AVR_BIN)avr-size

KERNEL_OPTIONS = -DVIDEO_MODE=1 -DTILE_HEIGHT=8 -DINTRO_LOGO=0 -DSOUND_MIXER=MIXER_TYPE_NULL -DMUSIC_VSYNC_PROCESS=0

COMMON   = -mmcu=$(MCU)
CFLAGS   = $(COMMON) -Wall -Wextra -std=gnu99 -DF_CPU=28636363UL -Os -fsigned-char -ffunction-sections -fdata-sections $(KERNEL_OPTIONS)
ASMFLAGS = $(COMMON) -DF_CPU=28636363UL -Os $(KERNEL_OPTIONS) -x assembler-with-cpp
LDFLAGS  = $(COMMON) -Wl,-Map=$(PROJECT).map -Wl,--gc-sections
INCLUDES = -I"$(KERNEL_DIR)" -I"$(FONT_DIR)" -I.

BUILD_DIR = build
OBJECTS = \
	$(BUILD_DIR)/uzeboxVideoEngineCore.o \
	$(BUILD_DIR)/uzeboxCore.o \
	$(BUILD_DIR)/uzeboxSoundEngineCore.o \
	$(BUILD_DIR)/uzeboxVideoEngine.o \
	$(BUILD_DIR)/pa7_capture.o \
	$(BUILD_DIR)/esp_probe.o

.PHONY: all clean size

all: $(BUILD_DIR)/$(PROJECT).uze size

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s | $(BUILD_DIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(BUILD_DIR)/uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s | $(BUILD_DIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(BUILD_DIR)/uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c | $(BUILD_DIR)
	$(CC) $(INCLUDES) $(CFLAGS) -Wno-unused-parameter -c $< -o $@

$(BUILD_DIR)/uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c | $(BUILD_DIR)
	$(CC) $(INCLUDES) $(CFLAGS) -Wno-unused-parameter -c $< -o $@

$(BUILD_DIR)/pa7_capture.o: pa7_capture.S pa7_capture.h | $(BUILD_DIR)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(BUILD_DIR)/esp_probe.o: esp_probe.c pa7_capture.h | $(BUILD_DIR)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

$(BUILD_DIR)/$(PROJECT).hex: $(BUILD_DIR)/$(TARGET)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(BUILD_DIR)/$(PROJECT).uze: $(BUILD_DIR)/$(PROJECT).hex $(INFO)
	$(PACKROM) $< $@ $(INFO)

size: $(BUILD_DIR)/$(TARGET)
	$(SIZE) -C --mcu=$(MCU) $<

clean:
	rm -rf $(BUILD_DIR) $(PROJECT).map
