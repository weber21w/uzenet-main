ROOT := /home/datastream/dev/uzebox-master
BUILD := build
all: $(BUILD)/TLSSTART.UZE
$(BUILD):
	mkdir -p $@
$(BUILD)/probe.elf: main.c Makefile | $(BUILD)
	avr-gcc -mmcu=atmega644 -DF_CPU=28636360UL -Os -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -Wl,--gc-sections -o $@ $<
$(BUILD)/probe.hex: $(BUILD)/probe.elf
	avr-objcopy -O ihex -R .eeprom $< $@
$(BUILD)/packrom: $(ROOT)/tools/packrom/packrom.cpp | $(BUILD)
	g++ -O2 $< -o $@
$(BUILD)/TLSSTART.UZE: $(BUILD)/probe.hex $(BUILD)/packrom gameinfo.properties protocol.json
	$(BUILD)/packrom $< $@ gameinfo.properties
