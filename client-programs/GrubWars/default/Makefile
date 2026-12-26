.DEFAULT_GOAL := all
###############################################################################
# GrubWars — 16-Color Hardware-Scrolling Destructible Artillery Game
#   - 160x208 4bpp viewport over 320x160 scrolling 16-color terrain in SPI RAM
#   - ESP8266 Coprocessor: PROC_GEN, PACKED_4BPP, VM (vmcc AI), PHYS_BATCH, HASH
#   - UzeNet PA7 (0x7E/0xA5 mux): 2P deterministic lockstep rooms
###############################################################################
PROJECT = GrubWars
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc

KERNEL_DIR ?= ../kernel
PACKROM_PY ?= python3 ../tools/packrom.py
GEN_VM_PY  ?= python3 ../tools/gen_vm_blob.py

COMMON = -mmcu=$(MCU)
KERNEL_OPTIONS = -DUOS_REMOTE=0 -DUOS_COPROC=1
KERNEL_OPTIONS += -DUOS_VIDEO_TEST=0 -DUOS_GUI=0
KERNEL_OPTIONS += -DVIDEO_MODE=0 -DINTRO_LOGO=0 -DCENTER_ADJUSTMENT=0
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC -DCUSTOM_SOUND_MIXER=1
KERNEL_OPTIONS += -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=167 -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DUART=0 -DRAM_TILES_COUNT=0 -DMAX_SPRITES=0
KERNEL_OPTIONS += -DNO_EEPROM=1 -DNO_EXT_JOYPAD=1 -DNO_SOFT_RESET=1
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=1 -DUZEOS_SPI_ARBITER=1

EXTRA_CFLAGS ?=
INCLUDES = -I"$(KERNEL_DIR)" -I".." -I"../scanlineMixer" -I"../coproc" -I"../network/vendor"

CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections -flto -MD -MP
CFLAGS += $(KERNEL_OPTIONS) -mcall-prologues $(EXTRA_CFLAGS)

ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -Os -flto -mcall-prologues -Wl,-Map=$(PROJECT).map -Wl,-gc-sections
HEX_FLASH_FLAGS = -R .eeprom

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o \
	spiram.o soundMixerUOSBuffered.o audio_buffered.o uos_spi.o \
	un_minimal_avr.o \
	gw_audio.o gw_coproc.o gw_net.o gw_gfx.o gw_terrain.o main.o

all: ../vm/gw_ai_vm_blob.h $(TARGET) $(PROJECT).hex $(PROJECT).UZE size

../vm/gw_ai_vm_blob.h: ../vm/gw_ai_vm.c ../tools/gen_vm_blob.py
	$(GEN_VM_PY)

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../videoModeGW/videoModeGW.s ../videoModeGW/color4bpp_scanline.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $(KERNEL_DIR)/uzeboxVideoEngineCore.s -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -fno-lto -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c ../videoModeGW/videoModeGW.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerUOSBuffered.o: ../scanlineMixer/soundMixerUOSBuffered.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

audio_buffered.o: ../audio_buffered.c ../uos_audio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c ../uos_spi.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

un_wire.o: ../network/vendor/un_wire.c ../network/vendor/un_wire.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

un_minimal.o: ../network/vendor/un_minimal.c ../network/vendor/un_minimal.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

un_minimal_avr.o: ../network/vendor/un_minimal_avr.S ../network/vendor/un_minimal.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

gw_audio.o: ../gw_audio.c ../gw_audio.h ../uos_audio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

gw_coproc.o: ../gw_coproc.c ../gw_coproc.h ../coproc/uzenet_coproc.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

gw_net.o: ../gw_net.c ../gw_net.h ../gw_coproc.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

gw_gfx.o: ../gw_gfx.c ../gw_gfx.h ../font5x7.inc ../videoModeGW/gw_display.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

gw_terrain.o: ../gw_terrain.c ../gw_terrain.h ../vm/gw_ai_vm_blob.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

main.o: ../main.c ../gw_weapons.h ../gw_terrain.h ../gw_gfx.h ../gw_coproc.h ../gw_net.h ../gw_audio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

$(PROJECT).UZE: $(PROJECT).hex ../gameinfo.properties
	$(PACKROM_PY) $(PROJECT).hex $(PROJECT).UZE ../gameinfo.properties

size: $(TARGET)
	avr-size -C --mcu=$(MCU) $(TARGET)

clean:
	rm -rf $(OBJECTS) $(PROJECT).elf $(PROJECT).hex $(PROJECT).UZE $(PROJECT).map *.d

-include $(wildcard *.d)
