## General Flags
RU_DOWNLOAD_RATE ?= 12000
PROJECT = RomUpdater
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc
INFO=../gameinfo.properties
UZEBOX_ROOT ?= $(if $(wildcard ../../../kernel),../../..,../../../../uzebox-master)
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin


## Kernel settings
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel

KERNEL_OPTIONS = -DVIDEO_MODE=80 -DSCREEN_TILES_H=80 -DINTRO_LOGO=0 -DSCREEN_TILES_V=22 #-DFIRST_RENDER_LINE=18
KERNEL_OPTIONS += -DUART=2 -DUART_RX_BUFFER_SIZE=256 -DUART_TX_BUFFER_SIZE=32 ##-DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DSOUND_MIXER=3 -DNO_CHANNELS=1 -DCONTROLLERS_VSYNC_READ=1
KERNEL_OPTIONS += -DCUSTOM_MIXER_FILE='"$(abspath ../video/mixer.s)"'
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=140 -DAUDIO_OUT_VSYNC_CYCLES=73
KERNEL_OPTIONS += -DUN_IN_BYTES=4 -DUN_RX_SPIR_SIZE=8192 -DUN_TUNNELS=1
KERNEL_OPTIONS += -DPF_USE_LSEEK=1 -DPF_USE_WRITE=1
## Demo settings
##DEMO_OPTIONS = -DFORMAT_EEPROM=1

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -O2 -fsigned-char -ffunction-sections 
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d 
CFLAGS += $(KERNEL_OPTIONS)
CFLAGS += $(DEMO_OPTIONS)
CFLAGS += -DNO_EEPROM_FORMAT=1 -DRU_FAST_VIDEO=1 -DRU_BAUD=224000UL
CFLAGS += -DRU_DOWNLOAD_RATE=$(RU_DOWNLOAD_RATE)UL
CFLAGS += -mcall-prologues -fdata-sections -ffreestanding -fomit-frame-pointer -fstack-usage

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
# NO_CHANNELS=1 uses the custom PCM mixer; the stock Track-based music engine
# is neither needed nor compatible with that configuration.
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o keyboard.o spiram.o pff.o diskio.o $(PROJECT).o Network.o Radio.o UpdateEngine.o Https.o Manifest.o platform_uart.o 

## Objects explicitly added by the user
LINKONLYOBJECTS = 

## Include Directories
INCLUDES = -I"../video" -I"$(KERNEL_DIR)" -I"$(KERNEL_DIR)/petitfatfs" 

## Resources
#RESOURCES = ../data/tiles.inc ../data/title.inc #../data/adpcm.inc

## Build
SRAM_RESERVE ?= 1050

all: $(RESOURCES) $(TARGET) $(PROJECT).hex $(PROJECT).eep $(PROJECT).lss $(PROJECT).uze size check-sram check-video

## Rebuild graphics resources
../data/tiles.inc: ../data/tiles.png ../data/tiles.xml
	$(UZEBIN_DIR)/gconvert ../data/tiles.xml

../data/title.inc: ../data/title.png ../data/title.xml
	$(UZEBIN_DIR)/gconvert ../data/title.xml

#../data/adpcm.inc: ../data/UzeMOD.raw
#	$(UZEBIN_DIR)/dconvert ../data/adpcm.cfg

## Generate local kernel forks before compiling either assembly source.
../video/generated.stamp: ../tools/generate_uart_video.py $(KERNEL_DIR)/uzeboxVideoEngineCore.s $(KERNEL_DIR)/videoMode80/videoMode80core.s $(KERNEL_DIR)/videoMode80/m80_cp437.s ../radioMixer/soundMixerSpyRadio.s
	python3 ../tools/generate_uart_video.py $(KERNEL_DIR) ../video
	touch $@
../video/core.s ../video/mode.s ../video/font.s ../video/mixer.s: ../video/generated.stamp
uzeboxSoundEngineCore.o: ../video/mixer.s ../video/generated.stamp
uzeboxVideoEngineCore.o: ../video/generated.stamp

## Compile Kernel files
uzeboxVideoEngineCore.o: ../video/core.s ../video/mode.s ../video/font.s ../video/UartService.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $< -o $@

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $< -o $@

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $< -o $@

keyboard.o: $(KERNEL_DIR)/keyboard.c $(DIRS)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

pff.o: $(KERNEL_DIR)/petitfatfs/pff.c $(KERNEL_DIR)/petitfatfs/pff.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c $(KERNEL_DIR)/petitfatfs/diskio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@


## Compile sources
%.o: ../%.c
	$(CC) $(INCLUDES) $(CFLAGS) -Os -c $< -o $@

##Link
$(TARGET): $(OBJECTS)
	 $(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS)  $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: %.hex $(INFO)
	python3 ../tools/verify_sram.py $(TARGET) --reserve $(SRAM_RESERVE)
	$(UZEBIN_DIR)/packrom $(PROJECT).hex $@ $(INFO)
	python3 -c "import pathlib; p=pathlib.Path('$@'); assert len(p.read_bytes()) <= 61952, 'ROM overlaps BL5'"

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}

.PHONY: check-sram
check-sram: $(TARGET)
	python3 ../tools/verify_sram.py $(TARGET) --reserve $(SRAM_RESERVE)

host-test:
	bash ../tests/run_host_tests.sh

## Clean target
.PHONY: clean
clean:
	-rm -rf $(RESOURCES) $(OBJECTS) $(PROJECT).* dep/* *.uze sd-root


## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)


.PHONY: check-video
check-video: $(TARGET)
	python3 ../tests/test_video_timing.py $(TARGET)
