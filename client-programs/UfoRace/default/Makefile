###############################################################################
# Makefile for the project UfoRace
###############################################################################

## General Flags
PROJECT = UfoRace
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc
INFO=gameinfo.properties
WITH_UZENET ?= 1

## Kernel settings
KERNEL_DIR ?= ../../../kernel
UZEBIN_DIR ?= $(KERNEL_DIR)/../bin
KERNEL_OPTIONS  = -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=UfoRaceMode23 -DVM23_ENABLE_TEXT=0 -DINTRO_LOGO=0
# Mode 23 is timed for the inline HSYNC mixer.  This also avoids the
# 524-byte VSync mix ring and its mix_buf/mix_pos/mix_bank symbols.
KERNEL_OPTIONS += -DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16
KERNEL_OPTIONS += -DSPI_RAM=1 -DTRUE_RANDOM_GEN=1 -DNO_EEPROM_FORMAT=1


## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fno-toplevel-reorder
# Both transports intentionally overlay Network_workspace's byte storage.
CFLAGS += -fno-strict-aliasing
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)
CFLAGS += -DWITH_UZENET=$(WITH_UZENET) -DWITH_LINK_CHAT=0


## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(PROJECT).map
LDFLAGS += -Wl,-gc-sections 


## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings


## Objects that must be built in order to link
KERNEL_OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o spiram.o
GAME_OBJECTS = NetworkWorkspace.o SerialLink.o $(PROJECT).o
ifeq ($(WITH_UZENET),1)
GAME_OBJECTS += UzeNet.o un_pad.o un_minimal_avr.o
endif
OBJECTS = $(KERNEL_OBJECTS) $(GAME_OBJECTS)

## Objects explicitly added by the user
LINKONLYOBJECTS = 

## Include Directories
INCLUDES = -I"$(KERNEL_DIR)" -I".." -I. -I../vendor/uzenet

## Resources
#RESOURCES = ../data/graphics.inc

## Build
all: $(RESOURCES) $(TARGET) $(PROJECT).hex $(PROJECT).eep $(PROJECT).lss $(PROJECT).uze size

# Keep source compatibility and the appended build manifest in sync. The
# generated config stamp also forces recompilation when WITH_UZENET changes.
.PHONY: FORCE
FORCE:

.build-config: FORCE
	python3 ../Tools/gen_network_config.py . --online $(WITH_UZENET) --build-options "$(MCU) $(KERNEL_OPTIONS)"

$(OBJECTS): .build-config

UzeNet.o: network_compat.h
network_compat.h release_identity.h $(INFO) romdata.bin: .build-config
	@test -f $@

un_pad.o: ../vendor/uzenet/un_pad.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

un_minimal_avr.o: ../vendor/uzenet/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

## Rebuild graphics resources
../data/graphics.inc: ../resources/graphics.xml
	$(UZEBIN_DIR)/gconvert ../resources/graphics.xml

## Compile Kernel files
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

spiram.o: $(KERNEL_DIR)/spiram.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

## Compile game sources
%.o: ../%.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

##Link
$(TARGET): $(OBJECTS)
	 $(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS)  $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: %.hex $(INFO) romdata.bin ../Tools/check_rom.py
	$(UZEBIN_DIR)/packrom $< $@ $(INFO)
	python3 ../Tools/check_rom.py $@
	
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
	-rm -rf $(OBJECTS) SpiStore.o $(PROJECT).* dep/* *.uze network_compat.h release_identity.h romdata.bin gameinfo.properties .build-config


## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
