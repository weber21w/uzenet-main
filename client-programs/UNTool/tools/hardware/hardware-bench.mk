# Invoke alongside default/Makefile. Nothing is added to the public ROM.
BENCH_BUILD ?= $(abspath ../build/hardware-1_7x-20261210/bench)
BENCH_SRC := $(abspath ../tools/hardware/avr)
BENCH_OBJECTS = $(filter-out UNTool.o pff.o diskio.o esp_rom.o esp_hw.o platform_uart.o platform_sd.o,$(OBJECTS)) pff_write.o $(BENCH_BUILD)/bench_diskio.o $(BENCH_BUILD)/bench_platform_sd.o $(BENCH_BUILD)/bench_hw.o $(BENCH_BUILD)/bench_uart.o
.PHONY: hardware-bench
hardware-bench: $(BENCH_BUILD)/HWTEST.UZE
$(BENCH_BUILD)/bench_main.o: $(BENCH_SRC)/bench_main.c $(BENCH_BUILD)/bench_assets.h
	$(CC) $(CFLAGS) $(INCLUDES) -Werror=implicit-function-declaration -I.. -I$(BENCH_SRC) -I$(BENCH_BUILD) -UPF_USE_WRITE -DPF_USE_WRITE=1 -c $< -o $@
$(BENCH_BUILD)/bench_rom.o: $(BENCH_SRC)/bench_rom.c $(BENCH_BUILD)/bench_stub.h
	$(CC) $(CFLAGS) $(INCLUDES) -I.. -I$(BENCH_SRC) -I$(BENCH_BUILD) -c $< -o $@
$(BENCH_BUILD)/bench_md5.o: $(BENCH_SRC)/bench_md5.c $(BENCH_SRC)/bench_md5.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@
$(BENCH_BUILD)/HWTEST.elf: $(BENCH_OBJECTS) $(BENCH_BUILD)/bench_main.o $(BENCH_BUILD)/bench_rom.o $(BENCH_BUILD)/bench_md5.o
	$(CC) $(LDFLAGS) -Werror=lto-type-mismatch $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)
$(BENCH_BUILD)/HWTEST.hex: $(BENCH_BUILD)/HWTEST.elf
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@
$(BENCH_BUILD)/HWTEST.UZE: $(BENCH_BUILD)/HWTEST.hex $(BENCH_BUILD)/BENCH.DEP $(BENCH_BUILD)/gameinfo.properties
	$(PACKROM) $< $@ $(BENCH_BUILD)/gameinfo.properties

# Instrumented production startup and installer. Same SD assets and kernel;
# only input waits are replaced by a private EEPROM screen snapshot.
UI_OBJECTS = $(filter-out UNTool.o esp_hw.o,$(OBJECTS)) diagnostics.o $(BENCH_BUILD)/hw_capture.o
.PHONY: hardware-ui
hardware-ui: $(BENCH_BUILD)/STARTUP.elf $(BENCH_BUILD)/INSTALLER.elf
$(BENCH_BUILD)/startup_capture.o: $(BENCH_BUILD)/startup_capture.c
	$(CC) $(CFLAGS) $(INCLUDES) -I.. -I$(BENCH_SRC) -Wno-unused-function -c $< -o $@
$(BENCH_BUILD)/installer_capture.o: $(BENCH_BUILD)/installer_capture.c
	$(CC) $(CFLAGS) $(INCLUDES) -I.. -I$(BENCH_SRC) -c $< -o $@
$(BENCH_BUILD)/snapshot_startup.o: $(BENCH_SRC)/ui_snapshot.c
	$(CC) $(CFLAGS) $(INCLUDES) -I.. -DBENCH_UI_KIND=1 -c $< -o $@
$(BENCH_BUILD)/snapshot_installer.o: $(BENCH_SRC)/ui_snapshot.c
	$(CC) $(CFLAGS) $(INCLUDES) -I.. -DBENCH_UI_KIND=2 -c $< -o $@
$(BENCH_BUILD)/STARTUP.elf: $(UI_OBJECTS) $(BENCH_BUILD)/startup_capture.o $(BENCH_BUILD)/snapshot_startup.o
	$(CC) $(LDFLAGS) $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)
$(BENCH_BUILD)/INSTALLER.elf: $(UI_OBJECTS) $(BENCH_BUILD)/installer_capture.o $(BENCH_BUILD)/snapshot_installer.o
	$(CC) $(LDFLAGS) $^ -o $@
	$(PYTHON) ../tools/verify_flash.py $@
	$(PYTHON) ../tools/verify_sram.py $@ --reserve $(SRAM_RESERVE)

$(BENCH_BUILD)/hw_capture.o: $(BENCH_BUILD)/hw_capture.c $(BENCH_SRC)/ui_snapshot.h
	$(CC) $(CFLAGS) $(INCLUDES) -I.. -I$(BENCH_SRC) -c $< -o $@

$(BENCH_BUILD)/bench_diskio_instrumented.inc: $(KERNEL_DIR)/petitfatfs/diskio.c ../tools/hardware/instrument_diskio.py
	$(PYTHON) ../tools/hardware/instrument_diskio.py $< $@
$(BENCH_BUILD)/bench_diskio.o: $(BENCH_SRC)/bench_diskio.c $(BENCH_BUILD)/bench_diskio_instrumented.inc
	$(CC) $(CFLAGS) $(INCLUDES) -I.. -I$(BENCH_BUILD) -UPF_USE_WRITE -DPF_USE_WRITE=1 -c $< -o $@
$(BENCH_BUILD)/bench_platform_sd.o: $(BENCH_SRC)/bench_platform_sd.c
	$(CC) $(CFLAGS) $(INCLUDES) -I.. -c $< -o $@
$(BENCH_BUILD)/bench_hw.o: $(BENCH_SRC)/bench_hw.c ../esp_hw.c
	$(CC) $(CFLAGS) $(INCLUDES) -I.. -c $< -o $@
$(BENCH_BUILD)/bench_uart.o: $(BENCH_SRC)/bench_uart.c ../platform_uart.c
	$(CC) $(CFLAGS) $(INCLUDES) -I.. -c $< -o $@
