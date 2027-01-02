.DEFAULT_GOAL := all
CC=avr-gcc
UZEBOX_ROOT ?= ../../../..
KERNEL=$(UZEBOX_ROOT)/kernel
PACKROM=$(UZEBOX_ROOT)/bin/packrom
FLAGS=-mmcu=atmega644 -DF_CPU=28636360UL -DPF_USE_LSEEK=0 -Os -mcall-prologues -g -std=gnu99 -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder -fno-tree-switch-conversion -include kconf.h -I$(KERNEL) -I../../network/vendor -Wall -Wextra -MMD -MP
OBJECTS=main.o renderer.o merge.o merge_avr.o network.o hash.o hash_avr.o un_minimal_avr.o game.o game-state.o nes_cpu.o tiles.o audio.o audio-waves.o pff.o diskio.o spiram.o uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o
.PHONY: all size
../nes/Native.inc ../nes/Data.inc nes-tables.bin &: ../../tools/nes/compile.py ../../reference/nes/Qbert-USA.nes
	python3 ../../tools/nes/compile.py
tiles.bin sprite-tiles.bin assets.h &: ../../tools/nes/graphics.py ../../reference/nes/Qbert-USA.nes
	python3 ../../tools/nes/graphics.py
renderer.o: assets.h
all: QBERT.UZE size
audio-assets.h assets.dat audio-waves.bin &: ../../tools/nes/audio_assets.py nes-tables.bin sprite-tiles.bin
	python3 ../../tools/nes/audio_assets.py
audio.o: audio-assets.h
audio-waves.o: audio-waves.S audio-waves.bin
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
merge_avr.o: merge_avr.S
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
game-state.o: game-state.S
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
pff.o: $(KERNEL)/petitfatfs/pff.c
	$(CC) $(FLAGS) -c $< -o $@
diskio.o: $(KERNEL)/petitfatfs/diskio.c
	$(CC) $(FLAGS) -c $< -o $@
spiram.o: $(KERNEL)/spiram.s
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
%.o: %.c
	$(CC) $(FLAGS) -c $< -o $@
compat.h: merge.c merge.h merge_avr.S game-state.S ../../tools/mode74/game_network.py main.c ../nes/Renderer.c ../nes/Game.c ../nes/Game.h ../nes/Cpu.c ../nes/Native.inc ../nes/Data.inc network.c network.h hash.c hash_avr.S kconf.h assets.h tiles.bin audio.c audio.h audio-assets.h assets.dat audio-waves.bin
	python3 ../../tools/mode74/game_network.py
network.o: network.c compat.h
un_minimal_avr.o: ../../network/vendor/un_minimal_avr.S
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
hash_avr.o: hash_avr.S
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
game.o: ../nes/Game.c ../nes/Game.h
	$(CC) $(FLAGS) -c $< -o $@
nes_cpu.o: ../nes/Cpu.c ../nes/Game.h ../nes/Native.inc ../nes/Data.inc nes-tables.bin
	$(CC) $(FLAGS) -c $< -o $@
renderer.o: ../nes/Renderer.c ../nes/Game.h
	$(CC) $(FLAGS) -c $< -o $@
tiles.o: tiles.S tiles.bin
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
uzeboxVideoEngineCore.o: $(KERNEL)/uzeboxVideoEngineCore.s kconf.h
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
uzeboxSoundEngineCore.o: $(KERNEL)/uzeboxSoundEngineCore.s kconf.h
	$(CC) $(FLAGS) -x assembler-with-cpp -c $< -o $@
uzeboxCore.o: $(KERNEL)/uzeboxCore.c kconf.h
	$(CC) $(FLAGS) -c $< -o $@
uzeboxSoundEngine.o: $(KERNEL)/uzeboxSoundEngine.c kconf.h
	$(CC) $(FLAGS) -c $< -o $@
uzeboxVideoEngine.o: $(KERNEL)/uzeboxVideoEngine.c kconf.h
	$(CC) $(FLAGS) -c $< -o $@
Qbert-mode74.elf: $(OBJECTS)
	$(CC) -mmcu=atmega644 -Wl,--gc-sections,--undefined=qbert_rom_identity,--undefined=stock_assets,--undefined=stock_layout,--undefined=stock_net_layout,--undefined=qbert_hash_layout,--section-start=.data=0x800662,--section-start=.game_state=0x800100,--section-start=.rowtypes=0x800D40,--section-start=.tiles=0xD200,--section-start=.audio=0x800D9F,-Map=Qbert-mode74.map $^ -o $@
Qbert-mode74.hex: Qbert-mode74.elf
	avr-objcopy -O ihex -R .eeprom $< $@
package.properties: ../../gameinfo.properties Makefile
	python3 -c 'from pathlib import Path; Path("package.properties").write_text(Path("../../gameinfo.properties").read_text().replace("Qbert Co-op","Qbert NES Co-op")+"dependency=assets.dat\n")'
QBERT.UZE: Qbert-mode74.hex package.properties assets.dat
	$(PACKROM) $< $@ package.properties
	python3 ../../tools/mode74/check_game_package.py
size: Qbert-mode74.elf
	avr-size -C --mcu=atmega644 $<
-include $(OBJECTS:.o=.d)
