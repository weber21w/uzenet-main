###############################################################################
# Makefile for the project UzenetRadio
###############################################################################

## General Flags
.DEFAULT_GOAL := all
PROJECT = UzenetRadio
GAME= UzenetRadio
RETURN_UZE = UN_RADIO.UZE
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO=../gameinfo.properties
UZEBOX_ROOT ?= ../../../../uzebox-master
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin/
UZENET_SERVER_RADIO_DIR ?= ../../../uzenet-radio
ROM_BUILD := $(shell python3 ../tools/uzenet_rom_metadata.py ../official-rom.json --field build)

## Kernel settings
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel
KERNEL_OPTIONS  = -DVIDEO_MODE=3 -DINTRO_LOGO=0 -DVRAM_TILES_H=32 -DSCREEN_TILES_V=16 -DFIRST_RENDER_LINE=56 -DRESOLUTION_EXT=1 -DSCROLLING=0 -DMAX_SPRITES=1 -DRAM_TILES_COUNT=4
KERNEL_OPTIONS += -DSOUND_MIXER=3 -DNO_CHANNELS=1
KERNEL_OPTIONS += -DCUSTOM_MIXER_FILE='"$(abspath ../radioMixer/soundMixerRadio.s)"'
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=156 -DAUDIO_OUT_VSYNC_CYCLES=215
# Stock ring is unused. Radio owns a 1152-byte ring with atomic 16-bit pointers.
KERNEL_OPTIONS += -DUART=1 -DUART_RX_BUFFER_SIZE=2 -DUART_TX_BUFFER_SIZE=2
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -mcall-prologues -fno-inline-small-functions -finline-functions-called-once -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d -fstack-usage
CFLAGS += $(KERNEL_OPTIONS)
CFLAGS += -I"$(KERNEL_DIR)" -include ../radio_audio_config.h -DRADIO_VIDEO_ASM_SOURCE='"$(abspath ../radioKernel/videoMode3/videoMode3core.s)"'
CFLAGS += -DUZENET_RADIO_BUILD=$(ROM_BUILD)UL
# ESP +UNDIAG relay to the server (RADIO_FIRMWARE_DEBUG=1) is off: its 772
# bytes now hold the setup diagnosis and UN_TOOL return. UN_TOOL and the
# bench tools read the ESP diagnostics directly.
CFLAGS += $(RADIO_EXTRA_CFLAGS)


## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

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
# The PCM mixer supplies process_music; NO_CHANNELS excludes the stock Track engine.
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o keyboard.o bootlib.o spiram.o radio_input_decode.o radio_text_edit.o uzenet_boot_client.o uzenet_radio_boot_platform.o radio_uart.o radio_boot_task.o radio_stack.o radio_controller.o radio_pcm.o $(GAME).o

## Objects explicitly added by the user
LINKONLYOBJECTS =

## Include Directories
INCLUDES = -I"$(KERNEL_DIR)" 

## Build
.PHONY: FORCE_CONFIG
FORCE_CONFIG:

.radio-build-config: FORCE_CONFIG
	@printf '%s\n' '$(KERNEL_DIR) $(CFLAGS)' > $@.tmp
	@if test -r $@ && cmp -s $@.tmp $@; then rm -f $@.tmp; else mv -f $@.tmp $@; fi

$(OBJECTS): .radio-build-config

all: $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze $(RETURN_UZE) size


## Compile Kernel files
uzeboxVideoEngineCore.o: ../radioKernel/uzeboxVideoEngineCore.s ../radioKernel/videoMode3/videoMode3core.s ../radioKernel/videoMode3/radioScanline.s ../radio_audio_config.h ../data/radio_tiles.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s ../radioMixer/soundMixerRadio.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

keyboard.o: $(KERNEL_DIR)/keyboard.c $(KERNEL_DIR)/keyboard.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

bootlib.o: $(KERNEL_DIR)/bootlib.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

## Compile game sources
spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

radio_client_protocol.o: ../radio_client_protocol.c ../radio_client_protocol.h
	$(CC) $(INCLUDES) $(CFLAGS) -O2 -c $<

radio_input_decode.o: ../radio_input_decode.c ../radio_input_decode.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

radio_pcm.o: ../radio_pcm.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c -o $@ $<

radio_boot_task.o: ../radio_boot_task.c ../radio_boot_task.h ../uzenet_boot_client.h
	$(CC) $(CFLAGS) -c -o $@ $<

radio_uart.o: ../radio_uart.c ../radio_uart.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

radio_stack.o: ../radio_stack.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

radio_controller.o: ../radio_controller.s $(KERNEL_DIR)/defines.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

radio_text_edit.o: ../radio_text_edit.c ../radio_text_edit.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzenet_boot_client.o: ../uzenet_boot_client.c ../uzenet_boot_client.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzenet_radio_boot_platform.o: ../uzenet_radio_boot_platform.c ../uzenet_boot_client.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

$(GAME).o: ../UzenetRadio.c ../radio_ssl_fault.h ../radio_hardware_bench.h ../radio_controller_read.h ../radio_controller_work.h ../radio_mode3_ui.h ../radio_network_task.h ../radio_boot_task.h ../data/radio_mode3_tiles.h ../radio_wallclock.h ../radio_client_protocol.c ../radio_client_protocol.h ../radio_input_decode.h ../radio_text_edit.h ../radio_config.h ../uzenet_boot_client.h ../official-rom.json ../tools/uzenet_rom_metadata.py
	$(CC) $(INCLUDES) $(CFLAGS) -Os -c  $<
##Link
$(TARGET): $(OBJECTS)
	 $(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS)  $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: $(TARGET) $(GAME).hex $(INFO) ../official-rom.json
	python3 ../tools/verify_sram.py $(TARGET) --reserve $(SRAM_RESERVE)
	$(UZEBIN_DIR)packrom $(GAME).hex $@ $(INFO)

$(RETURN_UZE): $(GAME).uze
	cp -f $(GAME).uze $(RETURN_UZE)

UNAME := $(shell sh -c 'uname -s 2>/dev/null || echo not')
AVRSIZEFLAGS := -A ${TARGET}
ifneq (,$(findstring MINGW,$(UNAME)))
AVRSIZEFLAGS := -C --mcu=${MCU} ${TARGET}
endif

# Retain a modest minimum and measure real paths with the emulator watermark.
SRAM_RESERVE ?= 256

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}
	@python3 ../tools/verify_sram.py $(TARGET) --reserve $(SRAM_RESERVE)


HOST_CC ?= cc
.PHONY: test-uart-cycles
test-uart-cycles: $(TARGET)
	avr-objdump -dz $(TARGET) > /tmp/uzenet-radio-cycles.dis
	avr-nm $(TARGET) > /tmp/uzenet-radio-cycles.sym
	python3 ../tests/test_uart_publication.py /tmp/uzenet-radio-cycles.dis /tmp/uzenet-radio-cycles.sym

.PHONY: test-stack-interrupts
test-stack-interrupts: $(TARGET)
	avr-objdump -dz $(TARGET) > /tmp/uzenet-radio-stack.dis
	avr-nm $(TARGET) > /tmp/uzenet-radio-stack.sym
	python3 ../tests/test_stack_interrupts.py /tmp/uzenet-radio-stack.dis /tmp/uzenet-radio-stack.sym

.PHONY: test-controller-cycles
test-controller-cycles: $(TARGET)
	python3 ../tests/test_controller_cycles.py $(TARGET)

.PHONY: host-test host-test-ui
host-test: host-test-ui
	$(HOST_CC) -std=c99 -O2 -Wall -Wextra -Werror -DRADIO_NATIVE47=1 -I$(UZENET_SERVER_RADIO_DIR) ../tests/test_encoded_buffer.c ../radio_client_protocol.c $(UZENET_SERVER_RADIO_DIR)/uzenet-radio-protocol.c -o /tmp/uzenet-radio-encoded-test
	/tmp/uzenet-radio-encoded-test
	python3 ../tests/test_audio_receive.py
	python3 ../tests/test_audio_timing_report.py
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I.. ../tests/test_firmware_debug.c -o /tmp/uzenet-radio-fw-debug-test
	/tmp/uzenet-radio-fw-debug-test
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -DRADIO_FIRMWARE_DEBUG=1 -I.. ../radio_boot_task.c ../tests/test_boot_task.c -o /tmp/uzenet-radio-fw-boot-test
	/tmp/uzenet-radio-fw-boot-test
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I.. ../tests/test_pcm_sink.c -o /tmp/uzenet-radio-pcm-test
	/tmp/uzenet-radio-pcm-test
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I.. ../radio_boot_task.c ../tests/test_boot_task.c -o /tmp/uzenet-radio-boot-task-test
	/tmp/uzenet-radio-boot-task-test
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I.. ../tests/test_stream_recovery.c -o /tmp/uzenet-radio-recovery-test
	/tmp/uzenet-radio-recovery-test
	python3 ../tests/test_recovery_handoff.py
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I.. ../tests/test_wallclock.c -o /tmp/uzenet-radio-wallclock-test
	/tmp/uzenet-radio-wallclock-test
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I.. -I$(UZENET_SERVER_RADIO_DIR) ../radio_client_protocol.c $(UZENET_SERVER_RADIO_DIR)/uzenet-radio-protocol.c ../tests/test_client_protocol.c -o /tmp/uzenet-radio-protocol-test
	/tmp/uzenet-radio-protocol-test
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I.. ../tests/test_jitter_layout.c -o /tmp/uzenet-radio-jitter-test
	/tmp/uzenet-radio-jitter-test
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I.. ../tests/test_boot_handoff.c -o /tmp/uzenet-radio-handoff-test
	/tmp/uzenet-radio-handoff-test
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I.. -I$(UZENET_SERVER_RADIO_DIR) ../radio_client_protocol.c $(UZENET_SERVER_RADIO_DIR)/uzenet-radio-protocol.c ../tests/test_codec_server.c -o /tmp/uzenet-radio-codec-test
	/tmp/uzenet-radio-codec-test
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I.. ../uzenet_boot_client.c ../tests/test_boot_client.c -o /tmp/uzenet-radio-boot-test
	/tmp/uzenet-radio-boot-test
	python3 ../tests/test_bootstrap_source.py
	python3 ../tests/test_recovery_source.py
	python3 ../tests/test_official_rom_identity.py
	python3 ../tests/test_update_check_source.py
	python3 ../tests/test_update_handoff_source.py
	python3 ../tests/test_radio_buttons_source.py
	python3 ../tests/test_untool_return_source.py
	@if [ -n "$(UZENET_SERVER_RADIO_DIR)" ]; then \
		python3 ../tools/check_server_contract.py "$(UZENET_SERVER_RADIO_DIR)/uzenet-radio-protocol.h"; \
	fi


host-test-ui:
	python3 ../tests/test_scroll_cache.py
	python3 ../tests/test_uart_decimal.py
	python3 ../tests/test_spectrum_layout.py
	python3 ../tests/test_mode3_graphics.py
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -I.. ../tests/test_controller_timing.c -o /tmp/uzenet-radio-controller-test
	/tmp/uzenet-radio-controller-test
	$(HOST_CC) -std=c11 -Wall -Wextra -Werror -I.. -o /tmp/uzenet-radio-ui-test ../radio_input_decode.c ../radio_text_edit.c ../tests/test_radio_ui_input.c
	/tmp/uzenet-radio-ui-test
	python3 ../tests/test_window_input_integration.py

## Clean target
.PHONY: clean
clean:
	-rm -rf $(OBJECTS) $(GAME).* dep/* *.uze *.UZE


## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)



