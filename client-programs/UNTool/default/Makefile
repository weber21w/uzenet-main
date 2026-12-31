## UNTool Uzebox build
PROJECT = UN_TOOL
PYTHON ?= python3
PACKROM ?= $(UZEBIN_DIR)/packrom
ESP_TARGET ?= esp8266
# SD serial capture is opt-in (0 frees ~2.2-4.5 KiB flash + 550 B SRAM per binary).
SERIAL_DUMP ?= 0
# Opt-in :6060 App Debug bridge (reuses BL6 HTTP server); enabled when SERIAL_DUMP=0.
LAN_DEBUG ?= $(if $(filter 0,$(SERIAL_DUMP)),1,0)
UI_TEXT_SHIFT ?= 3
ifneq ($(SERIAL_DUMP),0)
ifneq ($(SERIAL_DUMP),1)
$(error SERIAL_DUMP must be 0 or 1)
endif
endif
ifneq ($(LAN_DEBUG),0)
ifneq ($(LAN_DEBUG),1)
$(error LAN_DEBUG must be 0 or 1)
endif
endif
SERIAL_DUMP_OBJECTS = $(if $(filter 1,$(SERIAL_DUMP)),serial_dump.o)
SERIAL_DUMP_RING_OBJECTS = $(if $(filter 1,$(SERIAL_DUMP)),serial_dump_ring.o)
SERIAL_DUMP_FILE_OBJECTS = $(if $(filter 1,$(SERIAL_DUMP)),serial_dump_files.o)
LAN_DEBUG_OBJECTS = $(if $(filter 1,$(LAN_DEBUG)),lan_debug.o)
MCU = atmega644
TARGET = $(PROJECT).elf
# UNTool is qualified with AVR GCC 7.3 (VALIDATION.md). LTO objects from
# different GCC versions cannot be linked together, so a stray system avr-gcc
# fails late and leaves mixed objects. Prefer the project toolchain and refuse
# any other version unless explicitly allowed (CC=... UNTOOL_ALLOW_GCC=1).
UNTOOL_AVR_GCC ?= $(firstword $(wildcard $(HOME)/.local/share/joust-dev/avr/bin/avr-gcc $(HOME)/toolchains/avr-gcc-7.3/bin/avr-gcc))
CC = $(if $(UNTOOL_AVR_GCC),$(UNTOOL_AVR_GCC),avr-gcc)
UNTOOL_GCC_VERSION := $(shell $(CC) -dumpversion 2>/dev/null)
ifneq ($(UNTOOL_GCC_VERSION),7.3.0)
ifeq ($(UNTOOL_ALLOW_GCC),)
$(error UNTool needs AVR GCC 7.3.0, but $(CC) is "$(UNTOOL_GCC_VERSION)". Install it, set CC=/path/to/avr-gcc-7.3, or set UNTOOL_ALLOW_GCC=1)
endif
endif
INFO = ../gameinfo.properties
UZEBOX_ROOT ?= $(if $(wildcard ../../../kernel),../../..,../../../../uzebox-master)
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin

## Kernel settings
KERNEL_DIR ?= $(UZEBOX_ROOT)/kernel

KERNEL_OPTIONS = -DVIDEO_MODE=80 -DSCREEN_TILES_H=86 -DSCREEN_TILES_V=24
KERNEL_OPTIONS += -DM80_TILESET_SOURCE=\"esp_font.s\"
KERNEL_OPTIONS += -DSPIRAM_RELAX_GUARD=1 -DSPIRAM_PROBE_REPORT=1
# Null mixer: measured HSYNC helper body=208 cycles; sync edges at 68/136.
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=208 -DNULL_MIXER_SYNC0_WAIT=56 -DNULL_MIXER_HSYNC_WAIT=62
KERNEL_OPTIONS += -DINTRO_LOGO=0 -DSOUND_MIXER=MIXER_TYPE_NULL -DMUSIC_VSYNC_PROCESS=0
KERNEL_OPTIONS += -DUART=3 -DSOUND_CHANNEL_5_ENABLE=0 -DUART_RX_BUFFER_SIZE=256 -DUART_TX_BUFFER_SIZE=32
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=1
KERNEL_OPTIONS += -DPF_USE_LSEEK=1 -DPF_USE_WRITE=1
ifeq ($(ESP_TARGET),esp32c3)
KERNEL_OPTIONS += -DUNTOOL_ESP32C3
INFO = ../gameinfo-c3.properties
UZENET_DEP ?= ../build/firmware-c3/UZENET4.DEP
else ifneq ($(ESP_TARGET),esp8266)
$(error Unsupported ESP_TARGET $(ESP_TARGET))
endif

## Options common to compile, link, and assembly rules
# Intercept GCC's assembler, including LTO, to guard generated CLI sites.
export UNTOOL_REAL_AS := $(shell $(CC) -print-prog-name=as)
COMMON = -mmcu=$(MCU) -B$(abspath ../tools/avr-hsync)/

CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636363UL
CFLAGS += -flto -maccumulate-args -fno-inline-small-functions -fmerge-all-constants -Os -fsigned-char -ffunction-sections -fdata-sections
CFLAGS += -mcall-prologues -ffreestanding -fomit-frame-pointer
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS) -DUNTOOL_SERIAL_DUMP=$(SERIAL_DUMP) -DUNTOOL_LAN_DEBUG=$(LAN_DEBUG) -DUI_TEXT_SHIFT=$(UI_TEXT_SHIFT)
ifneq ($(NETWORK_OTA_TEST_DIR),)
CFLAGS += -DUNTOOL_NETWORK_OTA_TEST -I$(abspath $(NETWORK_OTA_TEST_DIR))
endif

ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON) -flto -flto-partition=none -Os -mcall-prologues -maccumulate-args -fno-inline-small-functions -fmerge-all-constants
LDFLAGS += -Wl,-Map=$(@:.elf=.map)
LDFLAGS += -Wl,-gc-sections
LDFLAGS += -Wl,--relax
# The stack monitor names the program in its reports by this number
# (stack_guard.c lists the names in the same order).
STACK_TOOL_ID ?= 0
LDFLAGS += -Wl,--defsym=StackGuardToolId=$(STACK_TOOL_ID)
UARTCON.elf: STACK_TOOL_ID = 1
TERMINAL.elf: STACK_TOOL_ID = 2
WIFI.elf: STACK_TOOL_ID = 3
DIAG.elf: STACK_TOOL_ID = 4
INSTALL.elf: STACK_TOOL_ID = 5
ENROLL.elf: STACK_TOOL_ID = 6
SDLOG.elf: STACK_TOOL_ID = 7
SSLIMP.elf: STACK_TOOL_ID = 8

HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

## Kernel, Petit FatFs, and UNTool objects
OBJECTS = \
	uzeboxVideoEngineCore.o \
	uzeboxCore.o \
	uzeboxSoundEngineCore.o \
	uzeboxVideoEngine.o \
	spiram.o \
	pff.o \
	diskio.o \
	UNTool.o \
	esp_tools.o \
	platform_uart.o \
	$(SERIAL_DUMP_OBJECTS) \
	$(LAN_DEBUG_OBJECTS) \
	platform_sd.o \
	ram_probe.o \
	ram_tools.o \
	bootloader.o \
	esp_cfg.o \
	esp_hw.o \
	esp_flash_layout.o \
	esp_at_cmd.o \
	esp_coproc_ctl.o \
	ip_address.o \
	esp_tls_connect.o \
	tool_update_check.o \
	esp_at_escape.o \
	esp_sysflash.o \
	esp_wifi_scan.o \
	esp_rom.o \
	esp_validate.o \
	esp_recovery.o \
	esp_app_update.o \
	esp_stub.o \
	video_sync.o \
	video_stack.o \
	ui_log.o \
	ui_settings.o \
	input_pad.o \
	input_keyboard.o \
	input_text.o \
	uzenet_config.o \
	uzenet_ca.o \
	uzenet_enroll.o \
	account_tools.o \
	esp_device.o \
	uzenet_cert.o \
	uzenet_assoc.o \
	remote_help_state.o \
	stack_guard.o

# Petit FatFs: UN_TOOL's own copy (see third_party/petitfatfs/UPSTREAM.txt).
PFF_DIR = ../third_party/petitfatfs
INCLUDES = -I../assets -I"$(KERNEL_DIR)" -I"$(PFF_DIR)"
SRAM_RESERVE ?= 512
# verify_stack.py fails a ROM whose deepest call chain can overrun SRAM.
# List a tool here only as a temporary exception (its overrun is then a
# warning). All tools currently pass.
STACK_WARN_ONLY ?=
# Bootloader V5/V6 installer, built from client-programs/BootJacker.
BOOTJACKER ?= ../../BootJacker/default/BJTOV5.UZE

# A failed check (flash, SRAM, stack, timing) must not leave its target behind.
.DELETE_ON_ERROR:

all: check-tree $(TARGET) $(PROJECT).hex $(PROJECT).eep $(PROJECT).lss $(PROJECT).UZE size check-sram

# Built from client-programs/BootJacker when missing (its output is not in git).
# A bundle without it fails prepare_release.py, which requires UZBOOT01.
../../BootJacker/default/BJTOV5.UZE:
	$(MAKE) -C ../../BootJacker/default

.PHONY: check-tree
check-tree:
	@test -f "$(KERNEL_DIR)/uzeboxCore.c" || { \
		echo "ERROR: set UZEBOX_ROOT to a checkout containing kernel and bin"; \
		exit 1; \
	}
	@test -x "$(PACKROM)" || { \
		echo "ERROR: missing executable $(PACKROM)"; \
		exit 1; \
	}

## Compile Uzebox kernel files
uzeboxVideoEngineCore.o: ../video_core.s $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

## Compile Petit FatFs from UN_TOOL's own copy
pff.o: $(PFF_DIR)/pff.c $(PFF_DIR)/pff.h $(PFF_DIR)/pffconf.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

diskio.o: ../platform_disk.c $(PFF_DIR)/diskio.c $(PFF_DIR)/diskio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

video_stack.o: ../video_stack.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

video_sync.o: ../video_sync.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

## Compile UNTool sources from the parent directory
esp_console.o: ../esp_console.c ../esp_console.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_tools.o: ../esp_tools.c ../esp_tools.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

UNTool.o: ../UNTool.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

platform_uart.o: ../platform_uart.c ../platform_uart.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

bootloader.o: ../bootloader.c ../bootloader.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

platform_sd.o: ../platform_sd.c ../platform_sd.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ram_probe.o: ../ram_probe.c ../ram_probe.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
ram_tools.o: ../ram_tools.c ../ram_probe.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_cfg.o: ../esp_cfg.c ../esp_cfg.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_hw.o: ../esp_hw.c ../esp_hw.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_flash_layout.o: ../esp_flash_layout.c ../esp_flash_layout.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_at_cmd.o: ../esp_at_cmd.c ../esp_at_cmd.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
# ENROLL's copy: no ping or saved-link-mode parsing.
esp_at_cmd_enroll.o: ../esp_at_cmd.c ../esp_at_cmd.h
	$(CC) $(INCLUDES) $(CFLAGS) -DESP_AT_ENROLL=1 -c $< -o $@

esp_coproc_ctl.o: ../esp_coproc_ctl.c ../esp_coproc_ctl.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

tool_update_check.o: ../tool_update_check.c ../tool_update_check.h ../untool_version.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_at_escape.o: ../esp_at_escape.c ../esp_at_escape.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_sysflash.o: ../esp_sysflash.c ../esp_sysflash.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_wifi_scan.o: ../esp_wifi_scan.c ../esp_wifi_scan.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_rom.o: ../esp_rom.c ../esp_rom.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_app_update.o: ../esp_app_update.c ../esp_app_update.h ../esp_extras.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
esp_stub.o: ../esp_stub.c ../esp_stub.h ../esp_extras.h ../esp_rom.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
esp_stock.o: ../esp_stock.c ../esp_extras.h ../esp_rom.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
esp_flash_backup.o: ../esp_flash_backup.c ../esp_backup.h ../esp_stub.h ../esp_extras.h ../md5.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
esp_backup_file.o: ../esp_backup_file.c ../esp_backup.h ../third_party/fatfs/ff.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
md5.o: ../md5.c ../md5.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_validate.o: ../esp_validate.c ../esp_validate.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_recovery.o: ../esp_recovery.c ../esp_recovery.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ui_log.o: ../ui_log.c ../ui_log.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

input_pad.o: ../input_pad.c ../input_keyboard.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

input_keyboard.o: ../input_keyboard.c ../input_keyboard.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

input_text.o: ../input_text.c ../input_text.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_config.o: ../uzenet_config.c ../uzenet_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_ca.o: ../uzenet_ca.c ../uzenet_ca.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

esp_device.o: ../esp_device.c ../esp_device.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

account_tools.o: ../account_tools.c ../account_tools.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_enroll.o: ../uzenet_enroll.c ../uzenet_enroll.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_cert.o: ../uzenet_cert.c ../uzenet_cert.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzenet_assoc.o: ../uzenet_assoc.c ../uzenet_assoc.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

## Link and package
$(TARGET): $(OBJECTS) diagnostics.o network_ota.o
	$(CC) $(LDFLAGS) $(OBJECTS) diagnostics.o network_ota.o -o $@

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

$(PROJECT)-base.uze: $(PROJECT).hex $(INFO) ../icon.raw ../tools/verify_video_timing.py
	$(PYTHON) ../tools/verify_flash.py $(TARGET)
	$(PYTHON) ../tools/verify_video_timing.py $(TARGET)
	$(PYTHON) ../tools/verify_spiram_timing.py $(TARGET)
	$(PACKROM) $< $@ $(INFO)

.PHONY: size
size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

.PHONY: check-sram
check-sram: $(TARGET)
	$(PYTHON) ../tools/verify_sram.py $(TARGET) --reserve $(SRAM_RESERVE)
	$(PYTHON) ../tools/verify_stack.py $(TARGET)

UZENET_FIRMWARE_ROOT ?= ../../../custom-firmware
UZENET_DEP ?= ../build/firmware/UZENET4.DEP
UZCA ?= ../build/firmware/UZCA.BIN
UZENET_1M_CHECKOUT ?=
UZENET_CHECKOUT ?=
# Both bundled firmware builds use --data-liveness --beacon-inactive-seconds 10.
BEACON_INACTIVE_SECONDS ?= 10
FULL_AT_SERVICES ?= 0

$(UZENET_DEP):
	@echo "ERROR: missing $@; run make firmware-dependency first"
	@exit 1

$(UZCA):
	@echo "ERROR: missing $@; supply trusted roots with UZCA=/path/to/UZCA.BIN"
	@exit 1

$(PROJECT).UZE: $(PROJECT)-base.uze UARTCON.uze TERMINAL.uze WIFI.uze DIAG.uze ENROLL.uze INSTALL.uze SDLOG.uze SSLIMP.uze $(UZENET_DEP) $(UZCA) $(BOOTJACKER) ../tools/build_sd_release.py ../tools/build_firmware_dependency.py ../BL5.TXT ../tools/esp_extras.py ../third_party/espressif-nonos-at/PROVENANCE.json ../third_party/esptool/esp8266_stub.h ../firmware-history.txt
	$(PYTHON) ../tools/build_sd_release.py --target $(ESP_TARGET) --uze $(PROJECT)-base.uze --ca "$(UZCA)" --firmware-dependency "$(UZENET_DEP)" --bootjacker "$(BOOTJACKER)" --console UARTCON.uze --terminal TERMINAL.uze --wifi WIFI.uze --diagnostics DIAG.uze --enrollment ENROLL.uze --installer INSTALL.uze --serial-dump SDLOG.uze --certificate-import SSLIMP.uze --esp-extras ../third_party/espressif-nonos-at --stub-header ../third_party/esptool/esp8266_stub.h --firmware-history ../firmware-history.txt --packrom "$(PACKROM)" --output . --update-output

.PHONY: firmware-dependency
firmware-dependency:
ifeq ($(ESP_TARGET),esp32c3)
	$(PYTHON) "$(UZENET_FIRMWARE_ROOT)/tools/package_c3_firmware.py"
else
	$(PYTHON) ../tools/build_uzenet_dependency.py --firmware-root "$(UZENET_FIRMWARE_ROOT)" --output ../build/firmware $(if $(UZENET_CHECKOUT),--checkout "$(UZENET_CHECKOUT)") $(if $(filter 1,$(FULL_AT_SERVICES)),--full-at-services) $(if $(UZENET_1M_CHECKOUT),--one-m-checkout "$(UZENET_1M_CHECKOUT)") --beacon-inactive-seconds $(BEACON_INACTIVE_SECONDS)
endif

.PHONY: sd-release
sd-release: $(PROJECT)-base.uze UARTCON.uze TERMINAL.uze WIFI.uze DIAG.uze ENROLL.uze INSTALL.uze SDLOG.uze SSLIMP.uze
	@test -f "$(BOOTJACKER)" || { echo "ERROR: build tools/bootjacker or set BOOTJACKER to BJTOV5.UZE"; exit 1; }
	@test -n "$(UZCA)" || { echo "ERROR: set UZCA=/etc/uzenet/enrollment/UZCA.BIN"; exit 1; }
	@test -f "$(UZENET_DEP)" || { echo "ERROR: missing $(UZENET_DEP); run make firmware-dependency"; exit 1; }
	$(PYTHON) ../tools/build_sd_release.py --target $(ESP_TARGET) --uze $(PROJECT)-base.uze --ca "$(UZCA)" --firmware-dependency "$(UZENET_DEP)" --bootjacker "$(BOOTJACKER)" --console UARTCON.uze --terminal TERMINAL.uze --wifi WIFI.uze --diagnostics DIAG.uze --enrollment ENROLL.uze --installer INSTALL.uze --serial-dump SDLOG.uze --certificate-import SSLIMP.uze --esp-extras ../third_party/espressif-nonos-at --stub-header ../third_party/esptool/esp8266_stub.h --firmware-history ../firmware-history.txt --packrom "$(PACKROM)" --output UNTool-SD

.PHONY: host-test
host-test:
	sh ../tests/run_host_tests.sh

.PHONY: clean
clean:
	-rm -f ssl_import_main.o ssl_import.o ssl_import_ui.o timezone_ui.o SSLIMP.elf SSLIMP.hex SSLIMP.uze SSLIMP.map
	-rm -f INSTALL.elf INSTALL.hex INSTALL.uze INSTALL.map installer_main.o installer.o esp_stock.o esp_flash_backup.o esp_backup_file.o md5.o
	-rm -f $(PROJECT)-base.uze
	-rm -rf $(OBJECTS) $(PROJECT).* serial_dump.o lan_debug.o esp_console_main.o esp_console.o update.o pff_write.o diskio_write.o uzenet_enroll_tools.o UARTCON.elf UARTCON.hex UARTCON.uze UARTCON.map dep/* TERMINAL.elf TERMINAL.hex TERMINAL.uze TERMINAL.map terminal_main.o console_history.o WIFI.elf WIFI.hex WIFI.uze WIFI.map wifi_main.o wifi_cfg_import.o diagnostics.o diagnostic_ui.o diagnostic_main.o remote_help.o DIAG.elf DIAG.hex DIAG.uze DIAG.map enroll_main.o serial_dump_ring.o esp_at_cmd_enroll.o ENROLL.elf ENROLL.hex ENROLL.uze ENROLL.map serial_dump_main.o serial_dump_files.o serial_dump_disk.o serial_dump_fatfs.o SDLOG.elf SDLOG.hex SDLOG.uze SDLOG.map diagnostic_export.o

-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)

# Shared terminal/updater helper embedded in the firmware dependency.
.PHONY: console
console: UARTCON.uze
esp_console_main.o: ../UNTool.c ../esp_tools.h
	$(CC) $(INCLUDES) $(CFLAGS) -Wno-unused-function -DESP_CONSOLE_STANDALONE -c $< -o $@
update.o: ../update.c ../update.h
	$(CC) $(INCLUDES) $(CFLAGS) -UPF_USE_WRITE -DPF_USE_WRITE=1 -c $< -o $@
pff_write.o: $(PFF_DIR)/pff.c $(PFF_DIR)/pff.h $(PFF_DIR)/pffconf.h
	$(CC) $(INCLUDES) $(CFLAGS) -UPF_USE_WRITE -DPF_USE_WRITE=1 -c $< -o $@
diskio_write.o: ../platform_disk.c $(PFF_DIR)/diskio.c $(PFF_DIR)/diskio.h
	$(CC) $(INCLUDES) $(CFLAGS) -UPF_USE_WRITE -DPF_USE_WRITE=1 -c $< -o $@
uzenet_enroll_tools.o: ../uzenet_enroll.c ../uzenet_enroll.h
	$(CC) $(INCLUDES) $(CFLAGS) -DESP_CONSOLE_STANDALONE -c $< -o $@
UARTCON.elf: $(filter-out UNTool.o pff.o diskio.o uzenet_enroll.o,$(OBJECTS)) uzenet_enroll_tools.o esp_console_main.o esp_console.o update.o pff_write.o diskio_write.o
	$(CC) $(LDFLAGS) $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)
	$(PYTHON) ../tools/verify_stack.py $@ $(if $(filter $@,$(STACK_WARN_ONLY)),--warn-only)
UARTCON.hex: UARTCON.elf
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
UARTCON.uze: UARTCON.hex ../console.properties ../icon.raw ../tools/verify_video_timing.py
	$(PYTHON) ../tools/verify_video_timing.py UARTCON.elf
	$(PYTHON) ../tools/verify_spiram_timing.py UARTCON.elf
	$(PACKROM) $< $@ ../console.properties

.PHONY: console-font
console-font:
	$(PYTHON) ../tools/build_console_font.py --kernel "$(KERNEL_DIR)" --output ../assets/esp_font.s
uzeboxVideoEngineCore.o: ../assets/esp_font.s




terminal_main.o: ../terminal_main.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
console_history.o: ../console_history.c ../console_history.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
TERMINAL.elf: $(filter-out UNTool.o pff.o diskio.o uzenet_enroll.o,$(OBJECTS)) terminal_main.o esp_console.o console_history.o pff_write.o diskio_write.o
	$(CC) $(LDFLAGS) $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)
	$(PYTHON) ../tools/verify_stack.py $@ $(if $(filter $@,$(STACK_WARN_ONLY)),--warn-only)
TERMINAL.hex: TERMINAL.elf
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
TERMINAL.uze: TERMINAL.hex ../console.properties ../icon.raw
	$(PYTHON) ../tools/verify_video_timing.py TERMINAL.elf
	$(PYTHON) ../tools/verify_spiram_timing.py TERMINAL.elf
	$(PACKROM) $< $@ ../console.properties

ip_address.o: ../ip_address.c ../ip_address.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
esp_tls_connect.o: ../esp_tls_connect.c ../esp_at_cmd.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

wifi_main.o: ../UNTool.c ../esp_tools.h ../wifi_cfg_import.h
	$(CC) $(INCLUDES) $(CFLAGS) -Wno-unused-function -DESP_WIFI_STANDALONE -c $< -o $@
wifi_cfg_import.o: ../wifi_cfg_import.c ../wifi_cfg_import.h ../platform_sd.h ../flash_text.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
WIFI.elf: $(filter-out UNTool.o,$(OBJECTS)) wifi_main.o wifi_cfg_import.o diagnostics.o
	$(CC) $(LDFLAGS) $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)
	$(PYTHON) ../tools/verify_stack.py $@ $(if $(filter $@,$(STACK_WARN_ONLY)),--warn-only)
WIFI.hex: WIFI.elf
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
WIFI.uze: WIFI.hex ../console.properties ../icon.raw
	$(PYTHON) ../tools/verify_video_timing.py WIFI.elf
	$(PYTHON) ../tools/verify_spiram_timing.py WIFI.elf
	$(PACKROM) $< $@ ../console.properties


diagnostics.o: ../diagnostics.c ../diagnostics.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
diagnostic_ui.o: ../diagnostic_ui.c ../diagnostics.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
diagnostic_main.o: ../diagnostic_main.c ../diagnostics.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
DIAG.elf: $(filter-out UNTool.o pff.o diskio.o,$(OBJECTS)) diagnostic_main.o diagnostics.o diagnostic_ui.o remote_help.o maintenance.o pff_write.o diskio_write.o
	$(CC) $(LDFLAGS) $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)
	$(PYTHON) ../tools/verify_stack.py $@ $(if $(filter $@,$(STACK_WARN_ONLY)),--warn-only)
DIAG.hex: DIAG.elf
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
DIAG.uze: DIAG.hex ../console.properties ../icon.raw
	$(PYTHON) ../tools/verify_video_timing.py DIAG.elf
	$(PYTHON) ../tools/verify_spiram_timing.py DIAG.elf
	$(PACKROM) $< $@ ../console.properties

installer_main.o: ../installer_main.c ../esp_tools.h ../diagnostics.h
	$(CC) $(INCLUDES) $(CFLAGS) -Werror=implicit-function-declaration -c $< -o $@
INSTALL.elf: $(filter-out UNTool.o pff.o diskio.o,$(OBJECTS)) installer_main.o installer.o esp_stock.o diagnostics.o pff_write.o diskio_write.o
	$(CC) $(LDFLAGS) -Werror=lto-type-mismatch $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)
	$(PYTHON) ../tools/verify_stack.py $@ $(if $(filter $@,$(STACK_WARN_ONLY)),--warn-only)
INSTALL.hex: INSTALL.elf
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
INSTALL.uze: INSTALL.hex ../installer.properties ../icon.raw
	$(PYTHON) ../tools/verify_video_timing.py INSTALL.elf
	$(PYTHON) ../tools/verify_spiram_timing.py INSTALL.elf
	$(PACKROM) $< $@ ../installer.properties

network_ota.o: ../network_ota.c ../network_ota.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@


.PHONY: FORCE_NETWORK_OTA_CONFIG
network_ota_build.flags: FORCE_NETWORK_OTA_CONFIG ../tools/build_mode_stamp.py
	$(PYTHON) ../tools/build_mode_stamp.py $@ "$(NETWORK_OTA_TEST_DIR)" "$(SERIAL_DUMP)" "$(UI_TEXT_SHIFT)" "$(LAN_DEBUG)"
$(OBJECTS) esp_console_main.o wifi_main.o diagnostic_main.o terminal_main.o installer_main.o enroll_main.o ssl_import_main.o ssl_import.o ssl_import_ui.o timezone_ui.o update.o uzenet_enroll_tools.o esp_at_cmd_enroll.o esp_flash_backup.o esp_backup_file.o diagnostic_export.o console_history.o esp_console.o diagnostics.o diagnostic_ui.o serial_dump_main.o serial_dump_disk.o: network_ota_build.flags ../untool_features.h ../ui_layout.h

remote_help.o: ../remote_help.c ../remote_help.h ../../../uzenet-common/remote_help.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

remote_help_state.o: ../remote_help_state.c ../remote_help_state.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
stack_guard.o: ../stack_guard.c ../stack_guard.h ../video_sync.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

lan_debug.o: ../lan_debug.c ../lan_debug.h ../esp_coproc_ctl.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ui_settings.o: ../ui_settings.c ../ui_layout.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
installer.o: ../installer.c ../esp_recovery.h ../untool_version.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
maintenance.o: ../maintenance.c ../ui_layout.h ../untool_version.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
ui_settings.o installer.o maintenance.o: network_ota_build.flags

enroll_main.o: ../UNTool.c ../esp_tools.h ../untool_version.h network_ota_build.flags
	$(CC) $(INCLUDES) $(CFLAGS) -Wno-unused-function -DESP_ENROLL_STANDALONE -c $< -o $@
# ENROLL links ring-only serial capture: it records to SPI RAM without the
# 512-byte SD sector buffer its network chain cannot spare; the next tool
# flushes the ring to the card.
ENROLL.elf: $(filter-out UNTool.o uzenet_enroll.o serial_dump.o esp_at_cmd.o,$(OBJECTS)) $(SERIAL_DUMP_RING_OBJECTS) esp_at_cmd_enroll.o enroll_main.o uzenet_enroll_tools.o diagnostics.o
	$(CC) $(LDFLAGS) $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)
	$(PYTHON) ../tools/verify_stack.py $@ $(if $(filter $@,$(STACK_WARN_ONLY)),--warn-only)
ENROLL.hex: ENROLL.elf
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
ENROLL.uze: ENROLL.hex ../console.properties ../icon.raw
	$(PYTHON) ../tools/verify_video_timing.py ENROLL.elf
	$(PYTHON) ../tools/verify_spiram_timing.py ENROLL.elf
	$(PACKROM) $< $@ ../console.properties

serial_dump_ring.o: ../serial_dump.c ../serial_dump.h
	$(CC) $(INCLUDES) $(CFLAGS) -DSERIAL_DUMP_RING_ONLY=1 -c $< -o $@
serial_dump.o: ../serial_dump.c ../serial_dump.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
serial_dump_main.o: ../serial_dump_main.c ../serial_dump.h ../esp_tools.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
ssl_import.o: ../ssl_import.c ../ssl_import.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
ssl_import_ui.o: ../ssl_import_ui.c ../ssl_import.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
timezone_ui.o: ../timezone_ui.c ../timezone_ui.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
serial_dump_files.o: ../serial_dump_files.c ../serial_dump.h ../third_party/fatfs/ff.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
FATFS_NAMES = -Ddisk_initialize=ff_disk_initialize -Ddisk_status=ff_disk_status -Ddisk_read=ff_disk_read -Ddisk_write=ff_disk_write -Ddisk_ioctl=ff_disk_ioctl
serial_dump_disk.o: ../serial_dump_disk.c ../third_party/fatfs/diskio.h
	$(CC) $(INCLUDES) $(CFLAGS) $(FATFS_NAMES) -c $< -o $@
serial_dump_fatfs.o: ../third_party/fatfs/ff.c ../third_party/fatfs/ff.h ../third_party/fatfs/ffconf.h
	$(CC) $(INCLUDES) $(CFLAGS) $(FATFS_NAMES) -c $< -o $@
diagnostic_export.o: ../diagnostic_export.c ../diagnostics.h ../third_party/fatfs/ff.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
SDLOG.elf: $(filter-out UNTool.o,$(OBJECTS)) serial_dump_main.o $(SERIAL_DUMP_FILE_OBJECTS) serial_dump_disk.o serial_dump_fatfs.o diagnostic_export.o diagnostic_ui.o diagnostics.o esp_flash_backup.o esp_backup_file.o md5.o
	$(CC) $(LDFLAGS) -Werror=lto-type-mismatch $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)
	$(PYTHON) ../tools/verify_stack.py $@ $(if $(filter $@,$(STACK_WARN_ONLY)),--warn-only)
SDLOG.hex: SDLOG.elf
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
SDLOG.uze: SDLOG.hex ../serial_dump.properties ../icon.raw
	$(PYTHON) ../tools/verify_video_timing.py SDLOG.elf
	$(PYTHON) ../tools/verify_spiram_timing.py SDLOG.elf
	$(PACKROM) $< $@ ../serial_dump.properties

ssl_import_main.o: ../ssl_import_main.c ../ssl_import.h ../timezone_ui.h ../esp_tools.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
SSLIMP.elf: $(filter-out UNTool.o,$(OBJECTS)) ssl_import_main.o ssl_import.o ssl_import_ui.o timezone_ui.o diagnostics.o
	$(CC) $(LDFLAGS) $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)
	$(PYTHON) ../tools/verify_stack.py $@ $(if $(filter $@,$(STACK_WARN_ONLY)),--warn-only)
SSLIMP.hex: SSLIMP.elf
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
SSLIMP.uze: SSLIMP.hex ../ssl_import.properties ../icon.raw
	$(PYTHON) ../tools/verify_video_timing.py SSLIMP.elf
	$(PYTHON) ../tools/verify_spiram_timing.py SSLIMP.elf
	$(PACKROM) $< $@ ../ssl_import.properties
