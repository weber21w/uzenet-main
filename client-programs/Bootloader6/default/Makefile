# Uzebox tree for bootlib.s, the 5x7 font and packrom: UNTool's release inputs
# (tools/fetch_release_inputs.py), or any Uzebox checkout via UZEBOX_ROOT=...
UZEBOX_ROOT ?= ../../UNTool/build/uzebox
###############################################################################
# Makefile for Bootloader
###############################################################################

## General Flags
PROJECT = Bootloader5
.DEFAULT_GOAL := all
GAME    = $(PROJECT)
VERSION = 6000
INFO    = gameinfo.properties
MCU     = atmega644
UART    = 0
TARGET  = $(GAME).elf
CC      = avr-gcc
OBJDIR  = obj
DEPDIR  = dep
DIRS    = $(OBJDIR) $(DEPDIR)

## Kernel settings
KERNEL_DIR = ../kernel
KERNEL_OPTIONS  = -DVIDEO_MODE=0
KERNEL_OPTIONS += -DINTRO_LOGO=0
ifeq ($(THIN_CLIENT),1)
BL_BAR_MATCH ?= 1
KERNEL_OPTIONS += -DTHIN_CLIENT=1
KERNEL_OPTIONS += -DBL_BAR_MATCH=$(BL_BAR_MATCH)
KERNEL_OPTIONS += -DVRAM_TILES_H=38
KERNEL_OPTIONS += -DVRAM_TILES_V=24
else
KERNEL_OPTIONS += -DTILESET_SIZE=95
KERNEL_OPTIONS += -DVRAM_TILES_H=38
KERNEL_OPTIONS += -DVRAM_TILES_V=24
endif
KERNEL_OPTIONS += -DP2_DISABLE=1


## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS  = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -O2 -fsigned-char
CFLAGS += -ffunction-sections -fno-toplevel-reorder -fno-tree-switch-conversion
CFLAGS += -MD -MP -MT $(*F).o -MF $(DEPDIR)/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)
CFLAGS += -DVERSION=0x$(VERSION)
CFLAGS += -DBL_UART=$(UART)
ifeq ($(PAGE_STATUS),1)
ifeq ($(filter $(TARGET),status-candidate.elf status-fit.elf fast-candidate.elf fast-fit.elf grant-fit.elf),)
$(error PAGE_STATUS needs a separate build; use make fit-status or measure-status)
endif
CFLAGS += -DPAGE_STATUS=1
endif
ifeq ($(TEXTURED_BAR),1)
ifneq ($(TARGET),bar-candidate.elf)
$(error TEXTURED_BAR is measurement-only; use make measure-bar)
endif
CFLAGS += -DTEXTURED_BAR=1
endif


ifeq ($(FAST_RX),1)
ifeq ($(filter $(TARGET),fast-candidate.elf fast-fit.elf grant-fit.elf),)
$(error FAST_RX needs a separate build; use make fit-fast or measure-fast)
endif
CFLAGS += -DFAST_RX=1
endif

ifeq ($(GRANT_RX),1)
ifneq ($(FAST_RX),1)
$(error GRANT_RX requires FAST_RX)
endif
CFLAGS += -DGRANT_RX=1
endif

.PHONY: measure-fast fit-fast check-fast fit-grant fit-thin check-thin
fit-thin:
	$(MAKE) THIN_CLIENT=1 OBJDIR=obj-thin-fit DEPDIR=dep-thin-fit TARGET=thin-fit.elf thin-fit.hex thin-fit.lss
	avr-size -A thin-fit.elf

check-thin: fit-thin
	python3 ../tools/check_thin_layout.py thin-fit.elf
	python3 ../tools/check_thin_video.py thin-fit.elf
	python3 ../tools/test_thin_avr.py thin-fit.elf

fit-grant:
	$(MAKE) FAST_RX=1 GRANT_RX=1 PAGE_STATUS=1 OBJDIR=obj-grant-fit DEPDIR=dep-grant-fit TARGET=grant-fit.elf LDFLAGS='$(subst -Map=$(GAME).map,-Map=grant-fit.map,$(LDFLAGS))' grant-fit.hex grant-fit.lss
	avr-size -A grant-fit.elf

.PHONY: check-grant
check-grant: fit-grant fit-status
	python3 ../tools/check_layout.py grant-fit.elf
	python3 ../tools/check_handoff.py grant-fit.elf
	python3 ../tools/check_required_rx.py grant-fit.elf
	python3 ../tools/check_spi_flags.py grant-fit.elf
	python3 ../tools/check_grant_rx.py grant-fit.elf --stress --report grant-validation.json
	python3 ../tools/check_grant_handoff.py grant-fit.elf --report grant-handoff-validation.json
	python3 ../tools/check_grant_sender.py
	python3 ../tools/check_multi_write.py grant-fit.elf --report multi-write-validation.json
	python3 ../tools/check_video.py grant-fit.elf status-fit.elf
	python3 ../tools/check_status.py grant-fit.elf
	python3 ../tools/check_font.py grant-fit.elf
	python3 ../tools/check_navigation.py grant-fit.elf
	python3 ../tools/check_retry.py grant-fit.elf

measure-fast:
	$(MAKE) FAST_RX=1 PAGE_STATUS=1 OBJDIR=obj-fast DEPDIR=dep-fast TARGET=fast-candidate.elf LDFLAGS='$(subst .text=0xF000,.text=0xED00,$(subst -Map=$(GAME).map,-Map=fast-candidate.map,$(LDFLAGS)))' fast-candidate.elf
	avr-size -A fast-candidate.elf

fit-fast:
	$(MAKE) FAST_RX=1 PAGE_STATUS=1 OBJDIR=obj-fast-fit DEPDIR=dep-fast-fit TARGET=fast-fit.elf LDFLAGS='$(subst -Map=$(GAME).map,-Map=fast-fit.map,$(LDFLAGS))' fast-fit.hex fast-fit.lss
	avr-size -A fast-fit.elf

check-fast: fit-fast fit-status
	python3 ../tools/check_layout.py fast-fit.elf
	python3 ../tools/check_handoff.py fast-fit.elf
	python3 ../tools/check_required_rx.py fast-fit.elf
	python3 ../tools/check_fast_rx.py fast-fit.elf --baseline status-fit.elf --stress --report fast-validation.json
	python3 ../tools/check_fast_frames.py fast-fit.elf --stress --report fast-frames-validation.json
	python3 ../tools/check_joypad.py fast-fit.elf
	python3 ../tools/check_video.py fast-fit.elf status-fit.elf
	python3 ../tools/check_upload.py fast-fit.elf
	python3 ../tools/check_status.py fast-fit.elf
	python3 ../tools/check_font.py fast-fit.elf
	python3 ../tools/check_navigation.py fast-fit.elf
	python3 ../tools/check_retry.py fast-fit.elf

## Assembly specific flags
ASMFLAGS  = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Linker flags
LDFLAGS  = $(COMMON)
ifeq ($(THIN_CLIENT),1)
LDFLAGS += -Wl,-Map=thin-fit.map
LDFLAGS += -Wl,-gc-sections
LDFLAGS += -Wl,--section-start=.text=0xF000
LDFLAGS += -Wl,--section-start=.tail=0xFF80
LDFLAGS += -Wl,--section-start=.prog=0xFF90
LDFLAGS += -nostdlib

## Intel Hex file production flags
HEX_FLASH_FLAGS  = -R .eeprom
HEX_FLASH_FLAGS += --set-section-flags .tail=alloc,load
HEX_FLASH_FLAGS += --set-section-flags .prog=alloc,load,code

## Objects for ESP8266 Thin-Client Bootloader 6 (zero SPI RAM, zero HSYNC UART ISR, 38x24 RAM font)
OBJECTS  = $(OBJDIR)/uzeboxVideoEngineCore.o
OBJECTS += $(OBJDIR)/uzeboxCore.o
OBJECTS += $(OBJDIR)/uzeboxSoundEngineCore.o
OBJECTS += $(OBJDIR)/sdlib.o
OBJECTS += $(OBJDIR)/sdwrite.o
OBJECTS += $(OBJDIR)/bl6_thin_boot.o
OBJECTS += $(OBJDIR)/bl6_rpc.o
OBJECTS += $(OBJDIR)/prog.o
else
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections
LDFLAGS += -Wl,--section-start=.text=0xF000
LDFLAGS += -Wl,--section-start=.tile=0xFF78
LDFLAGS += -Wl,--section-start=.prog=0xFF90
LDFLAGS += -nostdlib

## Intel Hex file production flags
HEX_FLASH_FLAGS  = -R .eeprom
HEX_FLASH_FLAGS += --set-section-flags .tile=alloc,load
HEX_FLASH_FLAGS += --set-section-flags .prog=alloc,load,code


## Objects that must be built in order to link
OBJECTS  = $(OBJDIR)/uzeboxVideoEngineCore.o
OBJECTS += $(OBJDIR)/uzeboxCore.o
OBJECTS += $(OBJDIR)/uzeboxSoundEngineCore.o
OBJECTS += $(OBJDIR)/sdlib.o
OBJECTS += $(OBJDIR)/spiram.o
OBJECTS += $(OBJDIR)/upload.o
OBJECTS += $(OBJDIR)/sdwrite.o
OBJECTS += $(OBJDIR)/dir.o
OBJECTS += $(OBJDIR)/proguze.o
OBJECTS += $(OBJDIR)/graphics.o
ifeq ($(PAGE_STATUS),1)
OBJECTS += $(OBJDIR)/status.o
endif
ifeq ($(TEXTURED_BAR),1)
OBJECTS += $(OBJDIR)/bar.o
endif
OBJECTS += $(OBJDIR)/res.o
OBJECTS += $(OBJDIR)/boot.o
OBJECTS += $(OBJDIR)/game.o
OBJECTS += $(OBJDIR)/tileset.o
OBJECTS += $(OBJDIR)/prog.o
endif

# Switching MCU/UART or a feature in an existing build directory must not
# silently reuse objects compiled for the previous hardware configuration.
.PHONY: FORCE
FORCE:
$(OBJDIR)/build-options.txt: FORCE | $(OBJDIR)
	@printf '%s\n' '$(MCU) UART=$(UART) VERSION=$(VERSION) THIN_CLIENT=$(THIN_CLIENT) BL_BAR_MATCH=$(BL_BAR_MATCH) PAGE_STATUS=$(PAGE_STATUS) FAST_RX=$(FAST_RX) GRANT_RX=$(GRANT_RX) TEXTURED_BAR=$(TEXTURED_BAR) $(KERNEL_OPTIONS)' > $@.tmp
	@cmp -s $@.tmp $@ || cp $@.tmp $@
	@rm $@.tmp
$(OBJECTS): $(OBJDIR)/build-options.txt Makefile ../kernel/uart.h

## Include Directories
INCLUDES = -I"$(KERNEL_DIR)"

## Build
all: $(TARGET) $(GAME).hex $(GAME).lss theme-editor size check-layout check-handoff check-uart check-required-rx check-video check-upload check-spiram check-font check-navigation check-retry check-sdwrite check-unfs-protocol check-crc

.PHONY: theme-editor
theme-editor: ../assets/UZENET.FNT
	$(MAKE) -C ../theme-editor

# Keep candidate objects separate. fit-status uses the real boot addresses;
# measurement targets relocate text for instruction models and never emit HEX.
.PHONY: measure-bar
.PHONY: measure-status
.PHONY: fit-status
fit-status:
	$(MAKE) PAGE_STATUS=1 OBJDIR=obj-status-fit DEPDIR=dep-status-fit TARGET=status-fit.elf LDFLAGS='$(subst -Map=$(GAME).map,-Map=status-fit.map,$(LDFLAGS))' status-fit.hex status-fit.lss
	avr-size -A status-fit.elf

measure-status:
	$(MAKE) PAGE_STATUS=1 OBJDIR=obj-status DEPDIR=dep-status TARGET=status-candidate.elf LDFLAGS='$(subst .text=0xF000,.text=0xED00,$(subst -Map=$(GAME).map,-Map=status-candidate.map,$(LDFLAGS)))' status-candidate.elf
	avr-size -A status-candidate.elf

.PHONY: check-status
check-status: fit-status
	python3 ../tools/check_status.py status-fit.elf

measure-bar:
	$(MAKE) TEXTURED_BAR=1 OBJDIR=obj-bar DEPDIR=dep-bar TARGET=bar-candidate.elf LDFLAGS='$(subst .text=0xF000,.text=0xEF00,$(subst -Map=$(GAME).map,-Map=bar-candidate.map,$(LDFLAGS)))' bar-candidate.elf
	avr-size -A bar-candidate.elf

.PHONY: check-bar
check-bar: measure-bar
	python3 ../tools/check_spiram.py bar-candidate.elf
	python3 ../tools/check_handoff.py bar-candidate.elf
	python3 ../tools/check_upload.py bar-candidate.elf
	python3 ../tools/check_font.py bar-candidate.elf

.PHONY: check-navigation
check-navigation: $(TARGET)
	python3 ../tools/check_navigation.py $(TARGET)

.PHONY: check-retry
check-retry: $(TARGET)
	python3 ../tools/check_retry.py $(TARGET)

.PHONY: check-handoff
check-handoff: $(TARGET)
	python3 ../tools/check_handoff.py $(TARGET)

.PHONY: check-layout
check-layout: $(TARGET)
ifeq ($(THIN_CLIENT),1)
	python3 ../tools/check_thin_layout.py $(TARGET)
else
	python3 ../tools/check_layout.py $(TARGET)
endif

.PHONY: check-uart
check-uart: $(TARGET)
	python3 ../tools/check_uart.py $(TARGET)

.PHONY: check-required-rx
check-required-rx: $(TARGET)
	python3 ../tools/check_required_rx.py $(TARGET)

.PHONY: check-video
check-video: $(TARGET)
	python3 ../tools/check_video.py $(TARGET)

.PHONY: check-crc
check-crc: $(TARGET)
	python3 ../tools/check_crc.py $(TARGET)

../assets/UZENET.FNT: ../assets/font-columns.txt ../tools/export_font.py
	python3 ../tools/export_font.py

.PHONY: check-font
check-font: $(TARGET) ../assets/UZENET.FNT
	python3 ../tools/check_font.py $(TARGET)

.PHONY: check-upload
check-upload: $(TARGET)
	python3 ../tools/check_upload.py $(TARGET)

# SPI device-model check against the normal linked upload firmware.
.PHONY: check-spiram
check-spiram: $(TARGET)
	python3 ../tools/check_spiram.py $(TARGET)

# Test-only images for private and application-side writers; not bootable.
.PHONY: check-sdwrite
check-sdwrite: sdwrite-check.elf bootlib-check.elf $(TARGET)
	python3 ../tools/check_sdwrite.py $^

# Host filesystem integration checks; requires dosfstools, no live card.
.PHONY: check-unfs-fat
check-unfs-fat:
	python3 ../tools/check_unfs_fat.py

.PHONY: check-unfs-protocol
check-unfs-protocol:
	python3 ../tools/check_unfs_protocol.py

# The nonbootable writer fixture also resolves sdlib's private loader adapters.
# Public writer tests still supply their own structure and buffer addresses.
sdwrite-check.elf: $(OBJDIR)/sdlib.o $(OBJDIR)/sdwrite.o
	$(CC) $(COMMON) -nostdlib -Wl,--defsym=res_sd_sector=0x900 -Wl,--defsym=res_sd_struct=0x10E9 -Wl,--defsym=res_file_list=0xD00 -Wl,-e,SD_Write_Sector -Wl,-u,SD_Write_Packet -Wl,--gc-sections $^ -o $@

bootlib-check.elf: $(OBJDIR)/bootlib-check.o
	$(CC) $(COMMON) -nostdlib -Wl,-e,SDC_Write_Sector $< -o $@

$(OBJDIR)/bootlib-check.o: $(UZEBOX_ROOT)/kernel/bootlib.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

# Writer is now linked into production; keep this target for comparison.
.PHONY: measure-sdwrite
measure-sdwrite: sdwrite-candidate.elf sdwrite-check.elf bootlib-check.elf $(TARGET)
	python3 ../tools/check_layout.py $<
	python3 ../tools/check_sdwrite.py sdwrite-check.elf bootlib-check.elf $(TARGET) $<
	avr-size -A $<

sdwrite-candidate.elf: $(OBJECTS)
	$(CC) $(subst -Map=$(GAME).map,-Map=sdwrite-candidate.map,$(LDFLAGS)) -Wl,-u,SD_Write_Packet $^ -o $@

# Catalog primitives remain test-only, without browser integration. Relocate
# ONLY these instruction-model ELFs; never generate a HEX from them.
CATALOG_LDFLAGS = $(subst .text=0xF000,.text=0xEF00,$(LDFLAGS))
catalog-candidate.elf: $(OBJECTS) $(OBJDIR)/catalog.o
	$(CC) $(subst -Map=$(GAME).map,-Map=catalog-candidate.map,$(CATALOG_LDFLAGS)) -Wl,-u,NetCatalog_Receive -Wl,-u,NetCatalog_Read $^ -o $@

.PHONY: measure-catalog
measure-catalog: catalog-candidate.elf
	avr-size -A $<

.PHONY: check-catalog
check-catalog: $(TARGET) catalog-candidate.elf
	python3 ../tools/check_upload.py $(TARGET) catalog-candidate.elf

# Catalog receive/read and SD writer; still no dispatcher/menu or candidate HEX.
network-candidate.elf: $(OBJECTS) $(OBJDIR)/catalog.o
	$(CC) $(subst -Map=$(GAME).map,-Map=network-candidate.map,$(CATALOG_LDFLAGS)) -Wl,-u,NetCatalog_Receive -Wl,-u,NetCatalog_Read -Wl,-u,SD_Write_Packet $^ -o $@

.PHONY: measure-network
measure-network: network-candidate.elf sdwrite-check.elf bootlib-check.elf $(TARGET)
	python3 ../tools/check_upload.py $(TARGET) $<
	python3 ../tools/check_sdwrite.py sdwrite-check.elf bootlib-check.elf $(TARGET) $<
	avr-size -A $<

## Directories
$(OBJDIR):
	mkdir -p $(OBJDIR)

$(DEPDIR):
	mkdir -p $(DEPDIR)

## Compile Kernel files
$(OBJDIR)/uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.s Makefile $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

## Compile game sources
$(OBJDIR)/upload.o: ../upload.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/spiram.o: ../spiram.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/sdlib.o: ../sdlib.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/sdwrite.o: ../sdwrite.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/catalog.o: ../catalog.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/dir.o: ../dir.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/proguze.o: ../proguze.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/graphics.o: ../graphics.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/bar.o: ../bar.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/status.o: ../status.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/res.o: ../res.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/boot.o: ../boot.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/game.o: ../game.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/tileset.o: ../tileset.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/prog.o: ../prog.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

../flash_font_128.s: ../assets/font-columns.txt ../tools/gen_flash_font.py
	python3 ../tools/gen_flash_font.py

$(OBJDIR)/flash_font_128.o: ../flash_font_128.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/bl6_thin_boot.o: ../bl6_thin_boot.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(OBJDIR)/bl6_rpc.o: ../bl6_rpc.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@


##Link
$(TARGET): $(OBJECTS) $(DIRS)
	 $(CC) $(LDFLAGS) $(OBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET) check-layout
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.lss: $(TARGET)
	avr-objdump -h -D -S $< > $@

UNAME := $(shell sh -c 'uname -s 2>/dev/null || echo not')
AVRSIZEFLAGS := -A ${TARGET}
ifneq (,$(findstring MINGW,$(UNAME)))
AVRSIZEFLAGS := -C --mcu=${MCU} ${TARGET}
endif

size: ${TARGET}
	@echo
	@avr-size ${AVRSIZEFLAGS}

## Clean target
.PHONY: clean
clean:
	-rm -rf $(DIRS)
	-rm -f  $(GAME).*
	-rm -f sdwrite-check.elf bootlib-check.elf
	-rm -f sdwrite-candidate.elf sdwrite-candidate.map
	-rm -f catalog-candidate.elf catalog-candidate.map
	-rm -f network-candidate.elf network-candidate.map
	-rm -rf obj-bar dep-bar
	-rm -f bar-candidate.elf bar-candidate.map
	-rm -rf obj-status dep-status
	-rm -f status-candidate.elf status-candidate.map
	-rm -rf obj-thin-fit dep-thin-fit
	-rm -f thin-fit.elf thin-fit.hex thin-fit.lss thin-fit.map

