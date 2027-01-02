.DEFAULT_GOAL := all
CC=avr-gcc
KERNEL=../../../kernel
FLAGS=-mmcu=atmega644 -DF_CPU=28636360UL -Os -g -std=gnu99 -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder -fno-tree-switch-conversion -DQBERT_MAX_CREATURES=8 -DQBERT_MAX_DISCS=6 -DQBERT_MAX_PARTICLES=6 -DQBERT_MAX_STARS=4 -include kconf.h -I$(KERNEL) -I../network/vendor -Wall -Wextra
OBJECTS=main.o assets.o uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o
.PHONY: all size
all: Qbert-mode74-probe.uze size
main.o: main.c kconf.h assets.h
	$(CC) $(FLAGS) -c $< -o $@
assets.o: assets.S assets.bin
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
Qbert-mode74-probe.elf: $(OBJECTS)
	$(CC) -mmcu=atmega644 -Wl,--gc-sections,--undefined=qbert_rom_identity,--undefined=qbert_mode74_assets,--section-start=.tiles=0x8000,-Map=Qbert-mode74-probe.map $(OBJECTS) -o $@
Qbert-mode74-probe.hex: Qbert-mode74-probe.elf
	avr-objcopy -O ihex -R .eeprom $< $@
package.properties: ../gameinfo.properties Makefile
	python3 -c 'from pathlib import Path; Path("package.properties").write_text(Path("../gameinfo.properties").read_text().replace("Qbert Co-op","Qbert Mode 74 Probe").replace("spiram=2","spiram=0")+"\ndependency=assets.dat\n");Path("assets.dat").write_bytes(b"QBERTM74 native scanout probe; not a full game port\n")'
Qbert-mode74-probe.uze: Qbert-mode74-probe.hex package.properties
	../../../bin/packrom $< $@ package.properties
	python3 ../tools/mode74/check_package.py
size: Qbert-mode74-probe.elf
	avr-size -C --mcu=atmega644 $<
