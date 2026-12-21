.DEFAULT_GOAL := all
###############################################################################
# UNOS remote client: selectable 2bpp/1bpp + full VFS container
###############################################################################
PROJECT = UNOS
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc
UOS_REMOTE ?= 1
UOS_REMOTE_BAUD ?= 223722
# Remote desktop uses four colors; the legacy local VM keeps its original ABI.
UOS_BPP ?= $(if $(filter 1,$(UOS_REMOTE)),2,1)
UOS_COLOR5 ?= 0
UOS_COPROC ?= 0
UOS_SCREEN_H ?=
UOS_VIDEO_TEST ?= 0
UOS_GUI ?= $(if $(filter 1:2,$(UOS_REMOTE):$(UOS_BPP)),1,0)
ifeq ($(UOS_REMOTE):$(UOS_BPP):$(UOS_COPROC),0:2:0)
$(error The legacy local VM requires UOS_BPP=1)
endif
# Sibling Uzebox SDK supplies packrom; the UNOS kernel is bundled below.
UZEBOX_ROOT ?= ../../../../uzebox-master
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin/
PACKROM ?= $(patsubst %/,%,$(UZEBIN_DIR))/packrom
KERNEL_DIR ?= ../kernel

COMMON = -mmcu=$(MCU)
KERNEL_OPTIONS = -DUOS_REMOTE=$(UOS_REMOTE) -DUOS_REMOTE_BAUD=$(UOS_REMOTE_BAUD)UL
KERNEL_OPTIONS += -DUZEOS_BPP=$(UOS_BPP) -DUZEOS_COLOR5=$(UOS_COLOR5) -DUOS_COPROC=$(UOS_COPROC) -DUOS_VIDEO_TEST=$(UOS_VIDEO_TEST)
ifneq ($(strip $(UOS_SCREEN_H)),)
KERNEL_OPTIONS += -DUZEOS_SCREEN_H=$(UOS_SCREEN_H)
endif
KERNEL_OPTIONS += -DUOS_GUI=$(UOS_GUI)
KERNEL_OPTIONS += -DVIDEO_MODE=0 -DINTRO_LOGO=0 -DCENTER_ADJUSTMENT=0
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC -DCUSTOM_SOUND_MIXER=1
KERNEL_OPTIONS += -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=167 -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DUART=0 -DRAM_TILES_COUNT=0 -DMAX_SPRITES=0
KERNEL_OPTIONS += -DNO_EEPROM=1 -DNO_EXT_JOYPAD=1 -DNO_SOFT_RESET=1
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0 -DUZEOS_SPI_ARBITER=1

INCLUDES = -I"$(KERNEL_DIR)" -I".." -I"../scanlineMixer" -I"../input"

CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections -MD -MP
CFLAGS += $(KERNEL_OPTIONS) -mcall-prologues
ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -Wl,-Map=$(PROJECT).map -Wl,-gc-sections

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o \
          bootlib_min.o spiram.o soundMixerUOSBuffered.o \
          audio_buffered.o uos_spi.o uos_vm.o uos_gfx.o uos_input.o cursor.o desktop.o window_server.o uos_vfs.o main.o

ifeq ($(UOS_COPROC),1)
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o bootlib_min.o spiram.o soundMixerUOSBuffered.o audio_buffered.o uos_spi.o uos_gfx.o uos_input.o uos_ps2.o remote_radio_codec.o cursor.o main.o
else ifeq ($(UOS_VIDEO_TEST),1)
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o bootlib_min.o spiram.o soundMixerUOSBuffered.o audio_buffered.o uos_spi.o uos_gfx.o uos_input.o cursor.o remote_uart.o remote_blank.o main.o
else ifeq ($(UOS_REMOTE),1)
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o bootlib_min.o spiram.o soundMixerUOSBuffered.o audio_buffered.o uos_spi.o uos_gfx.o uos_input.o cursor.o remote_uart.o remote_blank.o remote_memory.o remote_protocol.o remote_terminal.o remote_link.o main.o
endif

remote_uart.o: ../remote/uart.c ../remote/uart.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
remote_blank.o: ../remote/uart_blank.S ../remote/uart_rx.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
remote_memory.o: ../remote/memory.c ../remote/memory.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
remote_protocol.o: ../remote/protocol.c ../remote/protocol.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
remote_terminal.o: ../remote/terminal.c ../remote/terminal.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
remote_link.o: ../remote/link.c ../remote/link.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
remote_radio_codec.o: ../remote/radio_client_protocol.c ../remote/radio_client_protocol.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
ifeq ($(UOS_GUI),1)
OBJECTS += remote_desktop.o remote_stream.o remote_shell.o remote_radio.o remote_radio_codec.o
remote_radio.o: ../remote/radio.c ../remote/radio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
remote_shell.o: ../remote/shell.c ../remote/shell.h ../remote/apps.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
remote_desktop.o: ../remote/desktop.c ../remote/desktop.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
remote_stream.o: ../remote/stream.c ../remote/stream.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
endif

all: check UNOS.UZE size

check:
	python3 ../tools/gen_mono_scanline.py
	python3 ../tools/gen_color_scanline.py
	python3 ../tools/gen_color5_scanline.py
	python3 ../tools/compile_vm_benchmark.py
	python3 ../tools/compile_vm_calculator.py
	python3 ../tools/compile_vm_minesweeper.py
	python3 ../tools/compile_vm_2048.py
	python3 ../tools/check_video_timing.py
	python3 ../tools/check_color_video.py
	python3 ../tools/check_buffered_audio.py
	python3 ../tools/check_adpcm_os.py
	python3 ../tools/check_gfx_api.py
	python3 ../tools/check_input_cursor.py
	python3 ../tools/check_spi_vm.py
	python3 ../tools/check_window_server.py
	python3 ../tools/check_vfs.py

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../videoModeUzeOS/videoModeUzeOS.s ../videoModeUzeOS/mono_scanline.inc ../videoModeUzeOS/color_scanline.inc ../videoModeUzeOS/color5_scanline.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

# Keep startup C outside LTO; this mirrors the current MegaBomber kernel rule.
uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c ../videoModeUzeOS/videoModeUzeOS.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

bootlib_min.o: $(KERNEL_DIR)/bootlib_min.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerUOSBuffered.o: ../scanlineMixer/soundMixerUOSBuffered.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

audio_buffered.o: ../audio_buffered.c ../uos_audio.h ../uos_spi.h ../audio/generated/battle0_adpcm2.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c ../uos_spi.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_vm.o: ../uos_vm.c ../uos_vm.h ../uos_spi.h ../uos_audio.h ../window_server.h ../vm/generated/calculator.inc ../vm/generated/minesweeper.inc ../vm/generated/puzzle2048.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_gfx.o: ../gfx/uos_gfx.c ../gfx/uos_gfx.h ../uos_display.h ../videoModeUzeOS/videoModeUzeOS.h ../uos_spi.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@


uos_input.o: ../input/uos_input.c ../input/uos_input.h ../input/uos_ps2.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_ps2.o: ../input/uos_ps2.c ../input/uos_ps2.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

cursor.o: ../cursor.c ../cursor.h ../input/uos_input.h ../uos_display.h ../uos_spi.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

desktop.o: ../desktop.c ../desktop.h ../gfx/uos_gfx.h ../uos_display.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

window_server.o: ../window_server.c ../window_server.h ../uos_vm.h ../uos_spi.h ../cursor.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

../vm/generated/calculator.inc: ../vm/calculator.uos ../tools/compile_vm_calculator.py
	python3 ../tools/compile_vm_calculator.py

../vm/generated/minesweeper.inc: ../vm/minesweeper.uos ../tools/compile_vm_minesweeper.py
	python3 ../tools/compile_vm_minesweeper.py

../vm/generated/puzzle2048.inc: ../vm/puzzle2048.uos ../tools/compile_vm_2048.py
	python3 ../tools/compile_vm_2048.py


uos_vfs.o: ../vfs/uos_vfs.c ../vfs/uos_vfs.h ../vfs/uos_vfs_format.h
	$(CC) $(INCLUDES) $(CFLAGS) -I"../vfs" -c $< -o $@

UOSFS.img: ../tools/build_uos_vfs.py ../vm/generated/calculator.inc ../vm/generated/minesweeper.inc ../vm/generated/puzzle2048.inc
	python3 ../tools/build_uos_vfs.py --root .. --output $@

UNOS.UZE: $(PROJECT)-program.uze UOSFS.img ../tools/bundle_uos.py
	python3 ../tools/bundle_uos.py --rom $(PROJECT)-program.uze --vfs UOSFS.img --output $@

main.o: ../main.c ../videoModeUzeOS/videoModeUzeOS.h ../uos_display.h ../uos_audio.h ../desktop.h ../input/uos_input.h ../cursor.h ../uos_spi.h ../uos_vm.h ../window_server.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

$(PROJECT).hex: $(TARGET)
	avr-objcopy -O ihex -R .eeprom $< $@

$(PROJECT)-program.uze: $(PROJECT).hex ../gameinfo.properties
	$(PACKROM) $< $@ ../gameinfo.properties

$(PROJECT).lss: $(TARGET)
	avr-objdump -h -S $< > $@

size: $(TARGET)
	avr-size -C --mcu=$(MCU) $(TARGET)

clean:
	rm -rf $(OBJECTS) $(TARGET) $(PROJECT).hex $(PROJECT)-program.uze $(PROJECT).uze UNOS.UZE UOSFS.img $(PROJECT).lss $(PROJECT).map dep

.PHONY: all check clean size

# Compiler-generated dependencies include the selected main and scanline includes.
-include $(OBJECTS:.o=.d)

.PHONY: check-remote
check-remote:
	python3 ../tools/check_remote.py
	python3 ../tools/check_uart_ring.py
	python3 ../tools/check_bundle.py

# Switching the app profile must rebuild shared kernel and startup objects.
.PHONY: force-config
.uos-config: force-config
	@python3 ../tools/build_config.py --output $@ --value $(UOS_REMOTE):$(UOS_REMOTE_BAUD):$(UOS_BPP):$(UOS_COLOR5):$(UOS_COPROC):$(UOS_SCREEN_H):$(UOS_VIDEO_TEST):$(UOS_GUI)
$(OBJECTS): .uos-config
