CC=avr-gcc
KERNEL=/mnt/c/uzebox-master/kernel
PACKROM=/tmp/packrom-und
CFLAGS=-mmcu=atmega644 -DF_CPU=28636363UL -DVIDEO_MODE=80 -DPF_USE_WRITE=1 -DPF_USE_LSEEK=1 -Os -std=gnu99 -Wall -Wextra -ffunction-sections -fdata-sections -I. -I.. -I$(KERNEL) -I$(KERNEL)/petitfatfs
OBJECTS=main.o runner.o probes.o tables.o storage.o diskio.o pff.o
all: SPI_PROBE.UZE SPI_PROBE.lss
probes.S probes.h tables.c: generate.py
	python3 generate.py
main.o: main.c probe.h probes.h restore.h
	$(CC) $(CFLAGS) -c $< -o $@
%.o: %.c probe.h probes.h
	$(CC) $(CFLAGS) -c $< -o $@
probes.o: probes.S
	$(CC) $(CFLAGS) -c $< -o $@
storage.o: ../storage.c
	$(CC) $(CFLAGS) -c $< -o $@
diskio.o: platform_disk.c
	$(CC) $(CFLAGS) -c $< -o $@
pff.o: $(KERNEL)/petitfatfs/pff.c
	$(CC) $(CFLAGS) -c $< -o $@
SPI_PROBE.elf: $(OBJECTS)
	$(CC) -mmcu=atmega644 -Wl,--gc-sections,-Map=SPI_PROBE.map $^ -o $@
	python3 ../../UNTool/tools/verify_flash.py $@
	python3 ../../UNTool/tools/verify_sram.py $@ --reserve 512
SPI_PROBE.hex: SPI_PROBE.elf
	avr-objcopy -O ihex -R .eeprom $< $@
SPI_PROBE-base.uze: SPI_PROBE.hex gameinfo.properties
	$(PACKROM) $< $@ gameinfo.properties
SPI_PROBE.UZE: SPI_PROBE-base.uze
	python3 ../tools/package.py $< $@
SPI_PROBE.lss: SPI_PROBE.elf
	avr-objdump -d -z $< > $@
