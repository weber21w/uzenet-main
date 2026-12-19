# Uzebox tree for bootlib.s, the 5x7 font and packrom: UNTool's release inputs
# (tools/fetch_release_inputs.py), or any Uzebox checkout via UZEBOX_ROOT=...
UZEBOX_ROOT ?= ../../UNTool/build/uzebox
CC = avr-gcc
OPTIONS = -mmcu=atmega644p -DF_CPU=28636360UL -DVIDEO_MODE=0 -DP2_DISABLE=1 -DTILESET_SIZE=95 -DVRAM_TILES_H=38 -DVRAM_TILES_V=24 -DTEXTURED_BAR=1 -DBAR_DEMO=1
CFLAGS = $(OPTIONS) -Os -g -std=gnu99 -Wall -Wextra -ffunction-sections -fdata-sections -I../kernel -I$(UZEBOX_ROOT)/kernel
OBJECTS = build/video.o build/sound.o build/start.o build/bootlib.o build/demo.o build/assets.o build/bar.o build/graphics.o build/spiram.o build/spi_wait.o

.PHONY: all clean
all: build/BARDEMO.UZE
build:
	mkdir -p $@
build/start.s: ../theme-editor/make_start.py ../kernel/uzeboxCore.s | build
	python3 ../theme-editor/make_start.py $@
build/start.o: build/start.s
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/video.o: ../kernel/uzeboxVideoEngineCore.s ../kernel/videoMode0/videoMode0.s ../kernel/defines.h | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/sound.o: ../kernel/uzeboxSoundEngineCore.s ../kernel/soundMixerSaw.s | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/bootlib.o: $(UZEBOX_ROOT)/kernel/bootlib.s | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/demo.o: demo.c ../include/uzenet_bar.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/assets.o: assets.s ../assets/UZENET.FNT ../theme-editor/assets/preview-header.bin | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/bar.o: ../bar.s | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/graphics.o: ../graphics.s | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/spiram.o: ../spiram.s | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/spi_wait.s: ../sdlib.s | build
	python3 make_spi_wait.py $@
build/spi_wait.o: build/spi_wait.s
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/demo.elf: $(OBJECTS)
	$(CC) $(OPTIONS) -nostartfiles -Wl,--gc-sections,-Map=build/demo.map $(OBJECTS) -o $@
	avr-size -A $@
build/demo.bin: build/demo.elf
	avr-objcopy -O binary -R .eeprom $< $@
build/BARDEMO.UZE: build/demo.bin pack.py
	python3 pack.py
clean:
	rm -rf build
