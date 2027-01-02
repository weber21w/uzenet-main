.DEFAULT_GOAL := all
CC=avr-gcc
FLAGS=-mmcu=atmega644 -DF_CPU=28636360UL -Os -g -std=gnu99 -fsigned-char -ffunction-sections -fdata-sections -fno-strict-aliasing -DQBERT_PLATFORM_STUBS_OFF -DQBERT_MAX_CREATURES=8 -DQBERT_MAX_DISCS=6 -DQBERT_MAX_PARTICLES=6 -DQBERT_MAX_STARS=4 -I../platform -I../network/vendor -I.. -Wall -Wextra -MMD -MP
OBJECTS=Qbert.o QbertVideo.o QbertHardware.o NativeRaster.o NativeBackend.o NativeMain.o NativeNet.o NativeScanout.o un_minimal_avr.o un_pad.o
.PHONY: all prepare size
all: Qbert-native.uze size
prepare:
	python3 ../tools/native/prepare.py
NativeMain.c NativeNet.c NativeScanout.S native_compat.h: prepare
NativeMain.o NativeNet.o NativeScanout.o: prepare
Qbert.o: ../Qbert.c
	$(CC) $(FLAGS) -c $< -o $@
QbertVideo.o: ../QbertVideo.c
	$(CC) $(FLAGS) -c $< -o $@
QbertHardware.o: ../QbertHardware.c
	$(CC) $(FLAGS) -c $< -o $@
%.o: %.c
	$(CC) $(FLAGS) -c $< -o $@
NativeScanout.o: NativeScanout.S
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
un_minimal_avr.o: ../network/vendor/un_minimal_avr.S
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
un_pad.o: ../network/vendor/un_pad.c
	$(CC) $(FLAGS) -c $< -o $@
Qbert-native.elf: $(OBJECTS)
	$(CC) -mmcu=atmega644 -Wl,--gc-sections,--undefined=qbert_rom_identity,--undefined=qbert_hash_layout,-Map=Qbert-native.map $(OBJECTS) -o $@
Qbert-native.hex: Qbert-native.elf
	avr-objcopy -O ihex -R .eeprom $< $@
assets.dat: native_compat.h
	python3 -c 'from pathlib import Path; Path("assets.dat").write_bytes(b"QBERTNT1 native assets in flash\n"+Path("native_compat.h").read_bytes())'
package.properties: ../gameinfo.properties assets.dat
	python3 -c 'from pathlib import Path; Path("package.properties").write_text(Path("../gameinfo.properties").read_text().replace("Qbert Co-op","Qbert Native Prototype")+"\ndependency=assets.dat\n")'
Qbert-native.uze: Qbert-native.hex package.properties
	../../../bin/packrom $< $@ package.properties
	python3 ../tools/native/check_package.py
size: Qbert-native.elf
	avr-size -C --mcu=atmega644 $<
-include $(OBJECTS:.o=.d)
