.DEFAULT_GOAL := all
CC=avr-gcc
FLAGS=-mmcu=atmega644 -DF_CPU=28636360UL -Os -g -std=gnu99 -fsigned-char -ffunction-sections -fdata-sections -DQBERT_MAX_CREATURES=8 -DQBERT_MAX_DISCS=6 -DQBERT_MAX_PARTICLES=6 -DQBERT_MAX_STARS=4 -I../platform -Wall -Wextra
.PHONY: all size cache-bench
all: Qbert-mode74-native-test.uze size
NativeTest.o: NativeTest.c NativeTestAssets.h
	$(CC) $(FLAGS) -c $< -o $@
NativeScanout.o: NativeScanout.S NativePixels.inc
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
NativeTestAssets.o: NativeTestAssets.S native-test.bin
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
Qbert-mode74-native-test.elf: NativeTest.o NativeScanout.o NativeTestAssets.o
	$(CC) -mmcu=atmega644 -Wl,--gc-sections,--undefined=qbert_rom_identity,--undefined=native_test_assets,--section-start=.tiles=0xA000,-Map=Qbert-mode74-native-test.map $^ -o $@
Qbert-mode74-native-test.hex: Qbert-mode74-native-test.elf
	avr-objcopy -O ihex -R .eeprom $< $@
native-test.properties: ../gameinfo.properties NativeTest.mk
	python3 -c 'from pathlib import Path; Path("native-test.properties").write_text(Path("../gameinfo.properties").read_text().replace("Qbert Co-op","Qbert Native Shader Test").replace("spiram=2\n","")+"dependency=native-test.dat\n");Path("native-test.dat").write_bytes(b"QBERTM7N native shader test; not playable\n")'
Qbert-mode74-native-test.uze: Qbert-mode74-native-test.hex native-test.properties
	../../../bin/packrom $< $@ native-test.properties
	python3 ../tools/mode74/check_native_package.py $@ native-test.dat
size: Qbert-mode74-native-test.elf
	avr-size -C --mcu=atmega644 $<

cache-bench: Qbert-mode74-cache-bench.uze
	avr-size -C --mcu=atmega644 Qbert-mode74-cache-bench.elf
NativeBench.o: NativeTest.c CacheBench.h NativeTestAssets.h
	$(CC) $(FLAGS) -DNATIVE_CACHE_BENCH -c $< -o $@
CompactGame.o: CompactGame.c CompactGame.h CompactTiles.inc
	$(CC) $(FLAGS) -c $< -o $@
BoardRaster.o: BoardRaster.c BoardRaster.h BoardSprites.inc BoardGeometry.inc
	$(CC) $(FLAGS) -DQBERT_MODE74_COMPACT -c $< -o $@
BoardCache.o: BoardCache.c BoardCache.h
	$(CC) $(FLAGS) -DQBERT_MODE74_COMPACT -c $< -o $@
CacheBench.o: CacheBench.c CacheBench.h
	$(CC) $(FLAGS) -DQBERT_MODE74_COMPACT -c $< -o $@
Qbert-mode74-cache-bench.elf: NativeBench.o NativeScanout.o NativeTestAssets.o CompactGame.o BoardRaster.o BoardCache.o CacheBench.o
	$(CC) -mmcu=atmega644 -Wl,--gc-sections,--undefined=qbert_rom_identity,--undefined=native_test_assets,--undefined=native_cache_layout,--section-start=.tiles=0xA000,-Map=Qbert-mode74-cache-bench.map $^ -o $@
Qbert-mode74-cache-bench.hex: Qbert-mode74-cache-bench.elf
	avr-objcopy -O ihex -R .eeprom $< $@
cache-bench.properties: ../gameinfo.properties NativeTest.mk
	python3 -c 'from pathlib import Path; Path("cache-bench.properties").write_text(Path("../gameinfo.properties").read_text().replace("Qbert Co-op","Qbert Native Cache Bench")+"dependency=cache-bench.dat\n");Path("cache-bench.dat").write_bytes(b"QBERTM7N simulation and background cache component benchmark; held reference fixture; not playable\n")'
Qbert-mode74-cache-bench.uze: Qbert-mode74-cache-bench.hex cache-bench.properties
	../../../bin/packrom $< $@ cache-bench.properties
	python3 ../tools/mode74/check_native_package.py $@ cache-bench.dat
