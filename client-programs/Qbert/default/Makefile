.DEFAULT_GOAL := all
PROJECT = Qbert
MCU = atmega644
CC = avr-gcc
KERNEL_DIR = ../../../kernel
UZEBIN_DIR = ../../../bin
COMMON = -mmcu=$(MCU) -DF_CPU=28636360UL -Os -g -std=gnu99 -fsigned-char -ffunction-sections -fdata-sections -fno-strict-aliasing
OPTIONS = -DQBERT_PLATFORM_STUBS_OFF
OPTIONS += -DQBERT_MAX_CREATURES=8 -DQBERT_MAX_DISCS=6 -DQBERT_MAX_PARTICLES=6 -DQBERT_MAX_STARS=4
CFLAGS = $(COMMON) $(OPTIONS) -I../platform -I../network/vendor -Wall -Wextra -MMD -MP
ASFLAGS = $(CFLAGS) -x assembler-with-cpp
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections,--undefined=qbert_rom_identity,--undefined=qbert_hash_layout,-Map=$(PROJECT).map
OBJECTS = Qbert.o QbertMain.o QbertVideo.o QbertNet.o un_minimal_avr.o un_pad.o QbertCoproc.o QbertHardware.o video_4bpp.o
$(OBJECTS): Makefile
.PHONY: all size test
all: $(PROJECT).uze size
../network/compat.h: ../Qbert.c ../Qbert.h ../Qbert.inc ../QbertMain.c ../QbertClock.h ../QbertVideo.c ../network/QbertNet.c ../network/QbertNet.h ../QbertCoproc.c ../QbertCoproc.h ../QbertDamage.h ../QbertRle.h ../QbertSpans.h ../QbertVideo.h ../QbertHardware.c ../platform/uzebox.h ../platform/un_coproc_boot.h ../video/video_4bpp.S ../data/QbertCoprocAssets.h Makefile $(wildcard ../network/vendor/*.[chS])
	python3 ../tools/net_compat.py
../network/compat.h: ../tools/net_compat.py
QbertNet.o: ../network/compat.h
Qbert.o: ../Qbert.c
	$(CC) $(CFLAGS) -c $< -o $@
QbertMain.o: ../QbertMain.c
	$(CC) $(CFLAGS) -c $< -o $@
QbertVideo.o: ../QbertVideo.c ../data/QbertCoprocAssets.h
	$(CC) $(CFLAGS) -c $< -o $@
QbertNet.o: ../network/QbertNet.c
	$(CC) $(CFLAGS) -c $< -o $@
un_minimal.o: ../network/vendor/un_minimal.c
	$(CC) $(CFLAGS) -c $< -o $@
un_wire.o: ../network/vendor/un_wire.c
	$(CC) $(CFLAGS) -c $< -o $@
un_pad.o: ../network/vendor/un_pad.c
	$(CC) $(CFLAGS) -c $< -o $@
un_minimal_avr.o: ../network/vendor/un_minimal_avr.S
	$(CC) $(ASFLAGS) -c $< -o $@
QbertCoproc.o: ../QbertCoproc.c ../data/QbertCoprocAssets.h
	$(CC) $(CFLAGS) -c $< -o $@
QbertHardware.o: ../QbertHardware.c
	$(CC) $(CFLAGS) -c $< -o $@
video_4bpp.o: ../video/video_4bpp.S
	$(CC) $(ASFLAGS) -c $< -o $@
../data/QbertCoprocAssets.h: ../tools/coproc_assets.py ../reference/qbert08-gfx.bin
	python3 ../tools/coproc_assets.py
$(PROJECT).elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@
$(PROJECT).hex: $(PROJECT).elf
	avr-objcopy -O ihex -R .eeprom $< $@
# All runtime assets are in flash. The appended manifest exercises packrom's
# padded, single-file dependency contract without requiring SD sidecars.
assets.dat: ../network/compat.h
	python3 -c 'from pathlib import Path; Path("assets.dat").write_bytes(b"QBERTCP1 assets in flash\n" + Path("../network/compat.h").read_bytes())'
package.properties: ../gameinfo.properties assets.dat
	python3 -c 'from pathlib import Path; Path("package.properties").write_text(Path("../gameinfo.properties").read_text()+"\ndependency=assets.dat\n")'
$(PROJECT).uze: $(PROJECT).hex package.properties
	$(UZEBIN_DIR)/packrom $< $@ package.properties
	python3 ../tools/check_package.py
size: $(PROJECT).elf
	avr-size -C --mcu=$(MCU) $<
test:
	$(MAKE) -C ../tests test
-include $(OBJECTS:.o=.d)
