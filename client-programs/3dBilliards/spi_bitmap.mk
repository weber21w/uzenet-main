PROJECT = 3dBilliards
GAME = 3dBilliards
MCU = atmega644
CC = avr-gcc
KERNEL_DIR ?= ../kernel
UZEBIN_DIR ?= ../build/bin/
UZENET ?= 0
CPU_PLAYER ?= 0
AUDIO ?= 1
CUE_STICK ?= 1
TARGET = $(GAME).elf
COMMON = -mmcu=$(MCU)
OPTS = -DVIDEO_MODE=748 -DINTRO_LOGO=0 -DSCROLLING=0 -DVRAM_TILES_H=24 -DSCREEN_TILES_V=17 -DFRAME_LINES=136 -DFIRST_RENDER_LINE=60
OPTS += -DCONTROLLERS_VSYNC_READ=0 -DSNES_MOUSE=0 -DPOOL_SPI_BITMAP=1 -DPOOL_UZENET=$(UZENET) -DPOOL_CPU_PLAYER=$(CPU_PLAYER) -DPOOL_CPU_BANK_SHOTS=1 -DPOOL_CPU_COMBO_SHOTS=0
OPTS += -DPOOL_COMPACT_MODE13=1 -DPOOL_ROM_ONLY_BALL_RENDERER=1 -DPOOL_USE_INTERNAL_STRIPE_ATLAS=0 -DPOOL_BALL_AZ_FRAMES=8 -DPOOL_BALL_TILT_FRAMES=4
OPTS += -DPOOL_MODE13_NATIVE_PACKING=0 -DPOOL_TILE_BASE=128 -DPOOL_LOW_FLICKER_BALLS=1 -DPOOL_SMALL_BALL_ASSETS=1 -DPOOL_FAST_VISUALS=1
OPTS += -DPOOL_DRAW_CUE_STICK=$(CUE_STICK) -DPHYSICS_MAX_SUBSTEPS=8 -DNO_EEPROM_FORMAT=1 -include ../bitmap_config.h
ifeq ($(UZENET),1)
OPTS += -DUART=3 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16
endif
ifeq ($(AUDIO),1)
OPTS += -DPOOL_NO_AUDIO=0 -DSOUND_MIXER=1 -DSOUND_CHANNEL_5_ENABLE=0 -DMIXER_WAVES=\"pool_waves.inc\"
OPTS += -DNO_PC_TREMOLO=1 -DNO_PC_SLIDE=1 -DNO_PC_LOOP=1 -DNO_CHAN_EXPRESSION=1
else
OPTS += -DPOOL_NO_AUDIO=1 -DENABLE_MIXER=0 -DSOUND_MIXER=2 -DSOUND_CHANNEL_5_ENABLE=0
endif
CFLAGS = $(COMMON) -Wall -Wextra -Os -mcall-prologues -fno-inline-small-functions -fno-inline-functions-called-once -std=gnu99 -DF_CPU=28636360UL -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder -gdwarf-2 $(OPTS) -I.. -I$(KERNEL_DIR) -Idep -MMD -MP -MF dep/$(@F).d
LDFLAGS = $(COMMON) -flto -Wl,--relax,--gc-sections,-Map=$(GAME).map -T$(KERNEL_DIR)/uzebox_linkscript.x
KERNEL_OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o spiram.o
ifeq ($(AUDIO),1)
KERNEL_OBJECTS += uzeboxSoundEngine.o
endif
GAME_OBJECTS = billiards_game.o uze_billiards.o pool_table.o pool_math_tables.o pool_ball_frames.o pool_ball_palette.o spi_bitmap_renderer.o mode13_ball_assets.o mode13_palette.o pool_audio.o pool_net.o pool_net_avr.o bitmap_blit.o fixed_mul.o
ifeq ($(UZENET),1)
GAME_OBJECTS += un_minimal.o un_wire.o
endif
# Keep non-LTO wire helpers adjacent to the end of the LTO game section.
# AVR binutils relaxation otherwise overflows a short call at this ROM size.
OBJECTS = $(filter un_minimal.o un_wire.o,$(GAME_OBJECTS)) $(KERNEL_OBJECTS) $(filter-out un_minimal.o un_wire.o,$(GAME_OBJECTS))
CONFIG_TEXT = SPI_BITMAP|$(OPTS)|$(CFLAGS)
CONFIG_ID := $(shell printf '%s' '$(CONFIG_TEXT)' | cksum | awk '{print $$1}')
CONFIG_STAMP = dep/build-config-$(CONFIG_ID)
.PHONY: all uzenet balanced safe clean size ram-report
all: $(GAME).uze $(GAME).lss size
uzenet:
	$(MAKE) UZENET=1 all
balanced safe:
	$(MAKE) all
$(CONFIG_STAMP):
	@mkdir -p dep
	@rm -f dep/build-config-*
	@touch $@
$(OBJECTS): $(CONFIG_STAMP) ../bitmap_config.h
PACKAGE_SOURCES = $(wildcard ../*.c ../*.h ../*.inc ../*.S ../network/vendor/*.[ch]) ../spi_bitmap.mk

dep/package.stamp: $(PACKAGE_SOURCES) ../tools/package_uze.py ../shared-core.json ../gameinfo.properties $(CONFIG_STAMP)
	python3 ../tools/package_uze.py --generate dep --profile '$(OPTS)'
	printf 'spiram=2\n' >> dep/gameinfo.properties
	@touch $@
dep/pool_net_compat.h dep/gameinfo.properties dep/uze8ball-data.bin: dep/package.stamp
	@test -f $@
billiards_game.o: ../flat3d_view.h ../spi_bitmap.mk
billiards_game.o: CFLAGS += -include ../flat3d_view.h
pool_net.o: ../spi_bitmap.mk dep/pool_net_compat.h
$(filter-out un_minimal.o un_wire.o bitmap_blit.o fixed_mul.o,$(GAME_OBJECTS)): %.o: ../%.c
	$(CC) $(CFLAGS) $(if $(filter spi_bitmap_renderer.o,$@),-O2,) -flto -ftoplevel-reorder -c $< -o $@
bitmap_blit.o fixed_mul.o: %.o: ../%.S
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
un_minimal.o un_wire.o: ../spi_bitmap.mk
un_minimal.o un_wire.o: %.o: ../network/vendor/%.c
	# Non-LTO transport helpers must not short-jump across the whole game to
	# libgcc's shared epilogue; emit their ordinary local prologues/epilogues.
	$(CC) $(CFLAGS) -mno-call-prologues -c $< -o $@
uzeboxVideoEngineCore.o uzeboxSoundEngineCore.o spiram.o: %.o: $(KERNEL_DIR)/%.s
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
uzeboxCore.o uzeboxVideoEngine.o uzeboxSoundEngine.o: %.o: $(KERNEL_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@
$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@
	python3 ../tools/verify_bitmap_memory.py $@
%.hex: $(TARGET)
	avr-objcopy -O ihex -R .eeprom $< $@
%.lss: $(TARGET)
	avr-objdump -h -S $< > $@
%.uze: %.hex dep/gameinfo.properties dep/uze8ball-data.bin
	python3 ../tools/package_uze.py --hex $<
	$(UZEBIN_DIR)packrom $< $@ dep/gameinfo.properties
	python3 ../tools/package_uze.py --uze $@ --payload dep/uze8ball-data.bin
size: $(TARGET)
	avr-size -C --mcu=$(MCU) $<
ram-report: $(TARGET)
	avr-nm -S --size-sort -r $< | head -35
clean:
	rm -f *.o *.elf *.hex *.lss *.uze *.map
	rm -rf dep
-include $(wildcard dep/*.d)
