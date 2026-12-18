###############################################################################
# R.C. Pro-Am dedicated cold loader.
#
# This intentionally uses the exact MegaBomber pass348 local kernel,
# bootlib_min.s and spiram.s instead of the caller's global Uzebox kernel.
# Mode 18 is not running at all while FAT and SPI RAM are initialized.
###############################################################################
MCU = atmega644
CC = avr-gcc
UZEBIN_DIR ?= ../../../bin/
KERNEL_DIR = kernel
TARGET = RcProAmLoader.elf
HEX = RcProAmLoader.hex
UZE = RCPLOAD.UZE
INFO = gameinfo.properties

COMMON = -mmcu=$(MCU)
KERNEL_OPTIONS = -DVIDEO_MODE=1 -DTILE_WIDTH=8 -DTILE_HEIGHT=8 -DMODE1_FAST_VSYNC=1
KERNEL_OPTIONS += -DINTRO_LOGO=0 -DSOUND_MIXER=MIXER_TYPE_CUSTOM -DCUSTOM_SOUND_MIXER=1 -DNO_CHANNELS=1 -DENABLE_MIXER=0
KERNEL_OPTIONS += -DINCLUDE_DEFAULT_WAVES=0 -DSOUND_CHANNEL_5_ENABLE=0 -DCENTER_ADJUSTMENT=0
KERNEL_OPTIONS += -DSCREEN_TILES_V=22 -DVRAM_TILES_V=22 -DFIRST_RENDER_LINE=55
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=224 -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DMAP=0 -DMEGABOMBER_BASE_PARENT=1 -DMEGABOMBER_INTRO=1 -DMEGABOMBER_ADPCM=1 -DMEGABOMBER_ADPCM4=1 -DEXTERNAL_MUSIC=1 -DUART=0 -DCONTROLLERS_VSYNC_READ=0
KERNEL_OPTIONS += -DNO_EEPROM=1 -DNO_PC_LOOP=1 -DNO_PC_SLIDE=1
KERNEL_OPTIONS += -DNO_RAM_PATCH=1 -DNO_PC_NOTE_UP=1 -DNO_PC_NOTE_DOWN=1 -DNO_PC_NOTE_HOLD=1
KERNEL_OPTIONS += -DNO_CHANNEL_ALLOC=1 -DNO_MIDI_VOLUME=1 -DNO_MIDI_EXPRESSION=1 -DNO_MIDI_TREMOLO_LEVEL=1
KERNEL_OPTIONS += -DNO_PATCH_WAVE_STATE=1 -DNO_PCM_PATCHES=1 -DNO_MIDI_RUNNING_STATUS=1 -DONE_BYTE_MUSIC_DELTAS=1
KERNEL_OPTIONS += -DNO_JOYPAD_DETECT=1 -DNO_SOFT_RESET=1 -DNO_BOOT_COLOR_ADJUST=1 -DNO_EXT_JOYPAD=1

CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os
CFLAGS += -fsigned-char -ffunction-sections -fdata-sections -mcall-prologues $(KERNEL_OPTIONS)
ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -Wl,-Map=RcProAmLoader.map -Wl,-gc-sections
INCLUDES = -I"$(KERNEL_DIR)" -I"." -I".."

OBJECTS = loader_uzeboxVideoEngineCore.o loader_uzeboxCore.o loader_uzeboxVideoEngine.o \
          loader_soundMixerSpiRamAdpcm4.o loader_silent_adpcm_state.o loader_bootlib_min.o loader_spiram.o \
          loader_bootfs.o loader_main.o

.PHONY: all clean size
all: $(UZE) size

loader_uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

# Match MegaBomber's low-level policy: keep kernel startup as an ordinary TU.
loader_uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

loader_uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c $(KERNEL_DIR)/videoMode1/videoMode1.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

loader_soundMixerSpiRamAdpcm4.o: scanlineMixer/soundMixerSpiRamAdpcm4.s scanlineMixer/generated/spiram_adpcm4_music_lut.inc scanlineMixer/generated/spiram_adpcm4_aux_lut.inc
	$(CC) $(INCLUDES) -I"." -I"scanlineMixer" $(ASMFLAGS) -c $< -o $@

loader_silent_adpcm_state.o: silent_adpcm_state.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

loader_bootlib_min.o: $(KERNEL_DIR)/bootlib_min.s $(KERNEL_DIR)/bootlib_min.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

loader_spiram.o: $(KERNEL_DIR)/spiram.s $(KERNEL_DIR)/spiram.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

loader_bootfs.o: bootfs.c bootfs.h ../audio/title_adpcm4.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

loader_main.o: loader_main.c bootfs.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

$(HEX): $(TARGET)
	avr-objcopy -O ihex -R .eeprom $< $@

$(UZE): $(HEX) $(INFO)
	$(UZEBIN_DIR)packrom $(HEX) $@ $(INFO)

size: $(TARGET)
	@avr-size -C --mcu=$(MCU) $(TARGET)

clean:
	-rm -f $(OBJECTS) $(TARGET) $(HEX) $(UZE) RcProAmLoader.map
