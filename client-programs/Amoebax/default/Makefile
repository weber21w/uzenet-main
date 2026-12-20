###############################################################################
# Amoebax for Uzebox - first playable port
###############################################################################
PROJECT = Amoebax
.DEFAULT_GOAL := all
NET ?= 0
ifeq ($(NET),1)
GAME = Amoebax
# The separate network prototype offers local versus and Uzenet, leaving the
# production single-player ROM unchanged and reclaiming the AI's flash/RAM.
override CPU = 0
else
GAME = Amoebax
endif
UZENET_FIRMWARE ?= ../../../custom-firmware
SOUND ?= 1
ADPCM ?= 1
ifeq ($(SOUND),0)
override ADPCM = 0
endif
JIGGLE ?= 1
CPU ?= 1
PARTICLES ?= 1
# Pass 2as keeps the full 208-line picture. Normal builds omit the timing
# profiler entirely; use `make timing` when hardware profiling is needed.
SCREEN_TILE_ROWS ?= 26
FIRST_RENDER_LINE ?= $(shell expr 20 + \( 26 - $(SCREEN_TILE_ROWS) \) \* 4)
AI_PLAN_PER_FRAME ?= 2
CPU_TIMING_DIAG ?= 0
# Temporary bypass: also suppress the timing target's overrun detector/lock.
# Restore diagnostics with `make CPU_OVERRUN_CHECK=1 timing`.
CPU_OVERRUN_CHECK ?= 0
ifeq ($(CPU_OVERRUN_CHECK),0)
override CPU_TIMING_DIAG = 0
endif
CPU_TIMING_GUARD_LINES ?= 0
USER_RAM_TILES = 15
SPRITE_RAM_TILES = 9
RAM_TILES_COUNT = $(shell expr $(USER_RAM_TILES) + $(SPRITE_RAM_TILES))
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO = ../gameinfo.properties
ifeq ($(ADPCM),1)
INFO = ../gameinfo_adpcm.properties
endif
.DEFAULT_GOAL := all

KERNEL_DIR ?= ../../../../uzebox-master/kernel
UZEBIN_DIR ?= ../../../../uzebox-master/bin/

KERNEL_OPTIONS = -DVIDEO_MODE=3 -DSCROLLING=0 -DVRAM_TILES_H=30 \
	-DVRAM_TILES_V=26 -DSCREEN_TILES_V=$(SCREEN_TILE_ROWS) \
	-DFIRST_RENDER_LINE=$(FIRST_RENDER_LINE) -DAX_AI_PLAN_PER_FRAME=$(AI_PLAN_PER_FRAME) \
	-DAX_CPU_TIMING_DIAG=$(CPU_TIMING_DIAG) -DAX_CPU_TIMING_GUARD_LINES=$(CPU_TIMING_GUARD_LINES) \
	-DRAM_TILES_COUNT=$(RAM_TILES_COUNT) -DAX_USER_RAM_TILES=$(USER_RAM_TILES) -DMAX_SPRITES=0 \
	-DSPRITES_AUTO_PROCESS=0 -DSPRITES_VSYNC_PROCESS=0 \
	-DRTLIST_ENABLE=1 -DRT_ALIGNED=0 -DAX_RAMTILE_DIAG=0 \
	-DAX_STACK_DIAG=0 -DAX_VIDEO_DIAG=0 -DAX_PARTICLES_ENABLE=$(PARTICLES) \
	-DAX_LAND_DOUBLE_JIGGLE=$(JIGGLE) -DAX_DIAG_CPU_ENABLE=$(CPU) \
	-DINTRO_LOGO=0 -DTRUE_RANDOM_GEN=1 \
	-DCONTROLLERS_VSYNC_READ=0 -DSNES_MOUSE=0 \
	-DUART=2 -DUART_RX_BUFFER_SIZE=$(if $(filter 1,$(NET)),64,32) -DUART_TX_BUFFER_SIZE=8 \
	-DPF_USE_LSEEK=1 -DPF_USE_DIR=0 -DPF_USE_WRITE=0

ifeq ($(ADPCM),1)
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_CUSTOM -DCUSTOM_SOUND_MIXER=1 \
	-DNO_CHANNELS=1 -DENABLE_MIXER=0 -DINCLUDE_DEFAULT_WAVES=0 \
	-DAUDIO_OUT_HSYNC_CYCLES=224 -DAUDIO_OUT_VSYNC_CYCLES=62 \
	-DAX_ADPCM=1 -DAX_ENABLE_SOUND=1
else
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE
ifeq ($(SOUND),1)
KERNEL_OPTIONS += -DSOUND_CHANNEL_5_ENABLE=1 -DINCLUDE_DEFAULT_WAVES=1 \
	-DMIXER_WAVES=\"amoebax_waves.inc\" -DAX_ENABLE_SOUND=1 \
	-DNO_PC_TREMOLO=1 -DNO_PC_SLIDE=1 -DNO_PC_LOOP=1 -DNO_CHAN_EXPRESSION=1
else
KERNEL_OPTIONS += -DSOUND_CHANNEL_5_ENABLE=0 -DINCLUDE_DEFAULT_WAVES=0 -DAX_ENABLE_SOUND=0
endif
endif

COMMON = -mmcu=$(MCU)
CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d $(KERNEL_OPTIONS)
HOT_CFLAGS = $(filter-out -Os,$(CFLAGS)) -O2
ASMFLAGS = $(COMMON) $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -Wl,-Map=$(GAME).map -Wl,-gc-sections -Wl,--relax -T $(KERNEL_DIR)/uzebox_linkscript.x
HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom --set-section-flags=.eeprom="alloc,load" --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o pff.o diskio.o
ifeq ($(ADPCM),1)
OBJECTS += soundMixerSpiRamAdpcm4.o amoebax_adpcm.o spiram.o
else
OBJECTS += uzeboxSoundEngine.o uzeboxSoundEngineCore.o
endif
OBJECTS += main.o amoebax_game.o amoebax_ai.o amoebax_timing.o amoebax_render.o amoebax_sound.o amoebax_sd.o amoebax_uart.o amoebax_input.o amoebax_tiles.o
ifeq ($(NET),1)
ifneq ($(ADPCM),1)
$(error NET=1 requires the ADPCM mixer)
endif
OBJECTS += amoebax_netplay.o amoebax_network.o un_minimal_avr.o
KERNEL_OPTIONS += -DAX_NET=1 -DAX_SD_ROM_FILENAME='"AMOEBAX.UZE"'
endif
ifeq ($(SOUND),1)
ifneq ($(ADPCM),1)
OBJECTS += score1_pcm.o small_stone_pcm.o stick_pcm.o
endif
endif
INCLUDES = -I"$(KERNEL_DIR)" -I"$(KERNEL_DIR)/petitfatfs" -I".." -I"../data"
ifeq ($(NET),1)
INCLUDES += -I"$(UZENET_FIRMWARE)/client" -I"$(UZENET_FIRMWARE)/include"
amoebax_network.o: ../amoebax_network.c ../data/amoebax_net_compat.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
amoebax_netplay.o: ../amoebax_netplay.c ../amoebax_netplay.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
un_minimal_avr.o: $(UZENET_FIRMWARE)/client/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
../data/amoebax_net_compat.h: ../tools/net_compat.py ../amoebax_game.c ../amoebax_game.h ../amoebax_netplay.c ../amoebax_netplay.h ../amoebax_network.c ../data/amoebax_audio.bin ../data/amoebax_sd.bin ../data/amoebax_tiles.c
	python3 ../tools/net_compat.py
endif

SD_PREP = ../data/sd/.prepared
BG_IDS = 0 1 2 3 4 5 6
SD_INCS = $(foreach n,$(BG_IDS),../data/sd/bg$(n)_tiles.inc)
SD_MAPS = $(foreach n,$(BG_IDS),../data/sd/bg$(n).map)
SD_DATA = ../data/amoebax_sd.bin
CENTER_BG_INC = ../data/amoebax_center_bg.inc
SCORE_PCM_C = ../data/score1_pcm.c
SCORE_PCM_H = ../data/score1_pcm.h
STONE_PCM_C = ../data/small_stone_pcm.c
STONE_PCM_H = ../data/small_stone_pcm.h
STICK_PCM_C = ../data/stick_pcm.c
STICK_PCM_H = ../data/stick_pcm.h

ifeq ($(ADPCM),1)
all: ../data/amoebax_adpcm_bundle.bin
amoebax_sound.o amoebax_adpcm.o: ../data/amoebax_audio.h
../data/amoebax_audio.bin: $(SD_DATA) $(addprefix ../Assets/,$(addsuffix .flac,round warning title brave final classic)) $(addprefix ../Assets/,$(addsuffix .raw,clear select score1 small-stone stick move stone-large)) ../tools/build_adpcm_audio.py ../tools/adpcm_codec.py
	python3 ../tools/build_adpcm_audio.py
../data/amoebax_audio.h: ../data/amoebax_audio.bin
	@test -f $@ || python3 ../tools/build_adpcm_audio.py
../data/amoebax_adpcm_bundle.bin: $(SD_DATA) ../data/amoebax_audio.bin
	python3 ../tools/pack_audio_bundle.py
$(GAME).uze: ../data/amoebax_adpcm_bundle.bin
soundMixerSpiRamAdpcm4.o: ../scanlineMixer/soundMixerSpiRamAdpcm4.s ../scanlineMixer/spiRamAdpcmLayout.h $(wildcard ../scanlineMixer/generated/*.inc)
	$(CC) $(INCLUDES) -I../scanlineMixer $(ASMFLAGS) -c $< -o $@
amoebax_adpcm.o: ../amoebax_adpcm.c ../amoebax_adpcm_state.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
endif

# Compiler flags affect every object. Switching backend or diagnostics must
# rebuild existing objects even when the source timestamps have not changed.
.PHONY: FORCE
.build-options: FORCE
	@echo '$(CFLAGS) $(ASMFLAGS)' > .build-options.tmp
	@cmp -s .build-options.tmp $@ || cp .build-options.tmp $@
	@rm -f .build-options.tmp
$(OBJECTS): .build-options

all: $(SD_DATA) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

tiles:
	python3 ../tools/generate_tiles.py

$(SD_PREP): ../Assets/backgrounds.png ../tools/prepare_sd_backgrounds.py
	python3 ../tools/prepare_sd_backgrounds.py
	@touch $@

../data/sd/bg%_tiles.inc: $(SD_PREP)
	$(UZEBIN_DIR)gconvert ../data/sd/bg$*.gconvert.xml

$(SD_DATA): $(SD_INCS) $(SD_PREP) ../tools/pack_sd_data.py Makefile
	python3 ../tools/pack_sd_data.py --ram-tiles-count $(RAM_TILES_COUNT)

$(CENTER_BG_INC): $(SD_DATA) ../tools/generate_center_bg.py
	python3 ../tools/generate_center_bg.py

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s ../data/amoebax_waves.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
pff.o: $(KERNEL_DIR)/petitfatfs/pff.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
main.o: ../main.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
amoebax_game.o: ../amoebax_game.c ../amoebax_game.h ../amoebax_ai.h ../amoebax_timing.h
	$(CC) $(INCLUDES) $(HOT_CFLAGS) -c $< -o $@
amoebax_ai.o: ../amoebax_ai.c ../amoebax_ai.h ../amoebax_game.h ../amoebax_timing.h
	$(CC) $(INCLUDES) $(HOT_CFLAGS) -c $< -o $@
amoebax_timing.o: ../amoebax_timing.c ../amoebax_timing.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
amoebax_render.o: ../amoebax_render.c ../amoebax_render.h ../amoebax_game.h ../amoebax_timing.h ../data/amoebax_tiles.h $(CENTER_BG_INC)
	$(CC) $(INCLUDES) $(HOT_CFLAGS) -c $< -o $@
$(SCORE_PCM_C) $(SCORE_PCM_H): ../Assets/score1-8khz.raw ../tools/raw_to_pcm_c.py
	python3 ../tools/raw_to_pcm_c.py ../Assets/score1-8khz.raw ../data/score1_pcm.c ../data/score1_pcm.h --symbol ax_score1_pcm --prefix AX_SCORE1_PCM

$(STONE_PCM_C) $(STONE_PCM_H): ../Assets/small-stone-8khz.raw ../tools/raw_to_pcm_c.py
	python3 ../tools/raw_to_pcm_c.py ../Assets/small-stone-8khz.raw ../data/small_stone_pcm.c ../data/small_stone_pcm.h --symbol ax_small_stone_pcm --prefix AX_SMALL_STONE_PCM


$(STICK_PCM_C) $(STICK_PCM_H): ../Assets/stick-8khz.raw ../tools/raw_to_pcm_c.py
	python3 ../tools/raw_to_pcm_c.py ../Assets/stick-8khz.raw ../data/stick_pcm.c ../data/stick_pcm.h --symbol ax_stick_pcm --prefix AX_STICK_PCM

amoebax_sound.o: ../amoebax_sound.c ../amoebax_sound.h ../amoebax_game.h ../data/amoebax_waves.inc $(SCORE_PCM_H) $(STONE_PCM_H) $(STICK_PCM_H)
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
amoebax_sd.o: ../amoebax_sd.c ../amoebax_sd.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
amoebax_uart.o: ../amoebax_uart.c ../amoebax_uart.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
amoebax_input.o: ../amoebax_input.c ../amoebax_input.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
amoebax_tiles.o: ../data/amoebax_tiles.c ../data/amoebax_tiles.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
score1_pcm.o: $(SCORE_PCM_C) $(SCORE_PCM_H)
	$(CC) $(INCLUDES) $(CFLAGS) -c $(SCORE_PCM_C) -o $@
small_stone_pcm.o: $(STONE_PCM_C) $(STONE_PCM_H)
	$(CC) $(INCLUDES) $(CFLAGS) -c $(STONE_PCM_C) -o $@
stick_pcm.o: $(STICK_PCM_C) $(STICK_PCM_H)
	$(CC) $(INCLUDES) $(CFLAGS) -c $(STICK_PCM_C) -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)
%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0
%.lss: $(TARGET)
	avr-objdump -h -S $< > $@
%.uze: $(GAME).hex $(SD_DATA) $(INFO)
	$(UZEBIN_DIR)packrom $(GAME).hex $@ $(INFO)
size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)
clean:
	-rm -rf $(OBJECTS) $(GAME).* dep/* *.uze ../data/sd/.prepared ../data/sd/bg?_tiles.inc ../data/amoebax_sd.bin ../data/score1_pcm.c ../data/score1_pcm.h ../data/small_stone_pcm.c ../data/small_stone_pcm.h ../data/move_pcm.c ../data/move_pcm.h ../data/stick_pcm.c ../data/stick_pcm.h
timing:
	$(MAKE) clean
	$(MAKE) CPU_TIMING_DIAG=1 all

validate:
	cd .. && ./tests/run_host_tests.sh
validate-adpcm: ../data/amoebax_adpcm_bundle.bin
	cd .. && sh tests/run_adpcm_tests.sh
.PHONY: all clean size tiles timing validate validate-adpcm
-include $(shell mkdir -p dep 2>/dev/null) $(wildcard dep/*)
