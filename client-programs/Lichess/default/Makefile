###############################################################################
# Makefile for the project Lichess
###############################################################################

## General Flags
PROJECT = Lichess
GAME = Lichess
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO=../gameinfo.properties
UZEBOX_ROOT ?= $(if $(wildcard ../../../kernel),../../..,../../../../uzebox-master)
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin
PACKROM ?= $(UZEBIN_DIR)/packrom

## Kernel settings
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
KERNEL_OPTIONS  = -DVIDEO_MODE=5 -DINTRO_LOGO=1 -DSOUND_CHANNEL_4_ENABLE=1 -DSOUND_CHANNEL_2_ENABLE=1 -DSOUND_CHANNEL_3_ENABLE=1 -DSOUND_MIXER=1
KERNEL_OPTIONS += -DMAX_SPRITES=0 -DRAM_TILES_COUNT=0 -DENABLE_MIXER=1
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=256 -DUART_TX_BUFFER_SIZE=64
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -g3 -gdwarf-2 -std=gnu99 -DF_CPU=28636363UL -Os -fsigned-char -ffunction-sections -fdata-sections
CFLAGS += -mcall-prologues -fomit-frame-pointer
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)

## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -g3 -Wa,-gdwarf2

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections


## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings


## Objects that must be built in order to link
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o $(GAME).o ChessBoard.o Network.o Input.o InputHardware.o

## Objects explicitly added by the user
LINKONLYOBJECTS =

## Include Directories
INCLUDES = -I"$(KERNEL_DIR)"

## Build
.DELETE_ON_ERROR:
all: $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

# Kernel options affect controller-bus ownership; rebuild when they change.
$(OBJECTS): Makefile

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

## Compile game sources
$(GAME).o: ../$(GAME).c ../Lichess.h ../graphics.inc ../piece_maps.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

ChessBoard.o: ../ChessBoard.c ../ChessBoard.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

Network.o: ../Network.c ../Network.h ../../../uzenet-uzebox-client/uzenet_boot_client.h ../../../uzenet-uzebox-client/uzenet_rom_identity.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

Input.o: ../Input.c ../Input.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

InputHardware.o: ../InputHardware.c ../Input.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

UzenetCredentials.o: ../UzenetCredentials.c ../UzenetCredentials.h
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

%.uze: %.hex $(INFO) ../tools/pad_uze.py
	$(PACKROM) $(GAME).hex $@ $(INFO)
	python3 ../tools/pad_uze.py $@

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}


## Clean target
.PHONY: clean
graphics:
	python3 ../tools/build_graphics.py

.PHONY: graphics
clean:
	-rm -rf $(OBJECTS) $(GAME).* dep/*

## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
