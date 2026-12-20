# Uzebox tree for bootlib.s, the 5x7 font and packrom: UNTool's release inputs
# (tools/fetch_release_inputs.py), or any Uzebox checkout via UZEBOX_ROOT=...
UZEBOX_ROOT ?= ../../UNTool/build/uzebox
CC = avr-gcc
HOST_CXX ?= c++
OPTIONS = -mmcu=atmega644p -DF_CPU=28636360UL -DVIDEO_MODE=0 -DP2_DISABLE=1 -DTILESET_SIZE=95 -DVRAM_TILES_H=38 -DVRAM_TILES_V=24
CFLAGS = $(OPTIONS) -Os -g -std=gnu99 -Wall -Wextra -ffunction-sections -fdata-sections -I../kernel -I$(UZEBOX_ROOT)/kernel
OBJECTS = build/video.o build/sound.o build/start.o build/bootlib.o build/editor.o build/assets.o

.PHONY: all clean
all: build/UZENET.UZE

build:
	mkdir -p $@
../assets/UZENET.FNT: ../assets/font-columns.txt ../tools/export_font.py
	python3 ../tools/export_font.py
build/start.s: make_start.py ../kernel/uzeboxCore.s | build
	python3 make_start.py $@
build/start.o: build/start.s
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/video.o: ../kernel/uzeboxVideoEngineCore.s ../kernel/videoMode0/videoMode0.s ../kernel/defines.h | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/sound.o: ../kernel/uzeboxSoundEngineCore.s ../kernel/soundMixerSaw.s | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/bootlib.o: $(UZEBOX_ROOT)/kernel/bootlib.s | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/editor.o: editor.c ../include/uzenet_display.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/fonts.bin: make_fonts.py $(UZEBOX_ROOT)/kernel/videoMode22/arduboy_font5x7.inc ../assets/UZENET.FNT | build
	python3 make_fonts.py $(UZEBOX_ROOT)/kernel/videoMode22/arduboy_font5x7.inc
build/assets.o: assets.s ../assets/UZENET.FNT assets/preview-header.bin build/fonts.bin | build
	$(CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
build/editor.elf: $(OBJECTS)
	$(CC) $(OPTIONS) -nostartfiles -Wl,--gc-sections,-Map=build/editor.map $(OBJECTS) -o $@
	avr-size -A $@
build/editor.bin: build/editor.elf
	avr-objcopy -O binary -R .eeprom $< $@
build/editor.hex: build/editor.elf
	avr-objcopy -O ihex -R .eeprom $< $@
build/packrom: $(UZEBOX_ROOT)/tools/packrom/packrom.cpp | build
	$(HOST_CXX) -std=c++11 -O2 $< -o $@
build/UZENET.UZE: build/editor.bin build/editor.hex build/packrom pack_theme.py ../assets/UZENET.FNT assets/preview-header.bin
	python3 pack_theme.py
clean:
	rm -rf build
