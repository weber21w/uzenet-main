###############################################################################
# Makefile for the project UPETem
###############################################################################

## General Flags
PROJECT = UPETem
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc
INFO=../gameinfo.properties

## Kernel settings
KERNEL_DIR = ../../../kernel
UZEBIN_DIR = ../../../bin
PETITFATFS_DIR = $(KERNEL_DIR)/petitfatfs
VIDEO_MODE_PATH = $(abspath ../videoMode44)
PET_USE_PFF ?= 1
PET_VIDEO_DIAG ?= 0
PET_FAST_COLD_START ?= 1
PET_COPROC ?= 1
ifeq ($(PET_COPROC),1)
PET_CPU_ASM := 0
PET_CPU_IDLE_SKIP := 0
PET_UART_MODE := 0
else
PET_CPU_ASM ?= 1
PET_CPU_IDLE_SKIP ?= 1
PET_UART_MODE := 2
endif

KERNEL_OPTIONS  = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=$(VIDEO_MODE_PATH) -DINTRO_LOGO=0
KERNEL_OPTIONS += -DUART=$(PET_UART_MODE) -DUART_RX_BUFFER_SIZE=8 -DUART_TX_BUFFER_SIZE=2
KERNEL_OPTIONS += -DSOUND_MIXER=0 -DENABLE_MIXER=0 -DCONTROLLERS_VSYNC_READ=0
KERNEL_OPTIONS += -DINCLUDE_DEFAULT_WAVES=0 -DSPIRAM_DETECT_SIZE=1
KERNEL_OPTIONS += -DPET_COPROC=$(PET_COPROC) -DPET_VIDEO_DIAG=$(PET_VIDEO_DIAG) -DPET_FAST_COLD_START=$(PET_FAST_COLD_START) -DPET_CPU_ASM=$(PET_CPU_ASM) -DPET_CPU_IDLE_SKIP=$(PET_CPU_IDLE_SKIP)

PFF_OBJECTS =
CPU_ASM_OBJECTS =
SPIRAM_OBJECTS = spiram.o
ifeq ($(PET_COPROC),1)
SPIRAM_OBJECTS =
endif
ifeq ($(PET_CPU_ASM),1)
CPU_ASM_OBJECTS += pet6502_fast.o
endif
BUILD_CONFIG = .build-config-cp-$(PET_COPROC)-pff-$(PET_USE_PFF)-diag-$(PET_VIDEO_DIAG)-fastboot-$(PET_FAST_COLD_START)-cpuasm-$(PET_CPU_ASM)-idleskip-$(PET_CPU_IDLE_SKIP)-ieee1
ifeq ($(PET_USE_PFF),1)
KERNEL_OPTIONS += -DPET_USE_PFF=1 -DPF_USE_LSEEK=1 -DPF_USE_DIR=1 -DPET_RUNTIME_D64_TRAP=1
PFF_OBJECTS += pff.o diskio.o
endif

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fdata-sections
CFLAGS += -ffreestanding -fomit-frame-pointer -mcall-prologues -flto
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)

## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(PROJECT).map
LDFLAGS += -Wl,-gc-sections -Wl,--relax
LDFLAGS += -flto

## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

## Objects that must be built in order to link
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o $(SPIRAM_OBJECTS) keyboard.o $(PFF_OBJECTS) $(PROJECT).o soundMixerCustom.o $(CPU_ASM_OBJECTS)

## Objects explicitly added by the user
LINKONLYOBJECTS =

## Include Directories
INCLUDES = -I".." -I"$(KERNEL_DIR)"
ifeq ($(PET_USE_PFF),1)
INCLUDES += -I"$(PETITFATFS_DIR)"
endif

## Resources
GCONV = $(UZEBIN_DIR)/gconvert
RESOURCES = ../data/pet_charset1.inc ../data/pet_charset2.inc

## Build
all: $(RESOURCES) $(TARGET) $(PROJECT).hex $(PROJECT).eep $(PROJECT).lss $(PROJECT).uze size

$(BUILD_CONFIG):
	-rm -f .build-config-*
	@touch $@

$(OBJECTS): $(BUILD_CONFIG)

../data/pet_charset1.inc: ../data/pet_charset1.xml ../data/pet_charset1.png
	$(GCONV) $<

../data/pet_charset2.inc: ../data/pet_charset2.xml ../data/pet_charset2.png
	$(GCONV) $<

## Compile Kernel files
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

spiram.o: $(KERNEL_DIR)/spiram.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerCustom.o: ../soundMixerCustom.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

pet6502_fast.o: ../pet6502_fast.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

keyboard.o: $(KERNEL_DIR)/keyboard.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

pff.o: $(PETITFATFS_DIR)/pff.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

diskio.o: $(PETITFATFS_DIR)/diskio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

## Compile game sources
$(PROJECT).o: ../UPETem.c ../UPETem.h ../UPETem.inc ../Emulation.c ../Emulation.h ../pet_coproc.c ../pet_coproc.h ../pet_ieee.c ../pet_io_vm_gen.h $(RESOURCES)
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

##Link
$(TARGET): $(OBJECTS)
	 $(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS)  $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: $(TARGET)
	-$(UZEBIN_DIR)/packrom $(PROJECT).hex $@ $(INFO)

UNAME := $(shell sh -c 'uname -s 2>/dev/null || echo not')
AVRSIZEFLAGS := -A ${TARGET}
ifneq (,$(findstring MINGW,$(UNAME)))
AVRSIZEFLAGS := -C --mcu=${MCU} ${TARGET}
endif

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}

## Clean target
.PHONY: clean
clean:
	-rm -rf $(OBJECTS) pff.o diskio.o pet6502_fast.o $(PROJECT).* dep/* *.uze .build-config-pff-* ../data/pet_charset1.inc ../data/pet_charset2.inc

## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
