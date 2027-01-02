MCU     = atmega644
F_CPU   = 28636363UL
CC      = avr-gcc
OBJCOPY = avr-objcopy
SIZE    = avr-size

CFLAGS  = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -Wall -Wextra -std=c99 -ffunction-sections -fdata-sections
ASFLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -x assembler-with-cpp
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections

SRCS_C  = src/main.c src/coproc_client.c
SRCS_S  = src/video_4bpp.S
OBJS    = $(SRCS_C:.c=.o) $(SRCS_S:.S=.o)

TARGET  = uzesonic16

all: $(TARGET).hex $(TARGET).uze size

src/assets_data.h: tools/gen_assets.py
	python3 tools/gen_assets.py

src/main.o: src/main.c src/assets_data.h src/coproc_client.h
	$(CC) $(CFLAGS) -c $< -o $@

src/coproc_client.o: src/coproc_client.c src/assets_data.h src/coproc_client.h
	$(CC) $(CFLAGS) -c $< -o $@

src/video_4bpp.o: src/video_4bpp.S
	$(CC) $(ASFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(TARGET).uze: $(TARGET).elf
	$(OBJCOPY) -O binary -R .eeprom $< $(TARGET).bin
	python3 -c 'import struct,zlib; d=open("$(TARGET).bin","rb").read(); h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; struct.pack_into("<I",h,8,len(d)); struct.pack_into("<H",h,12,2026); h[14:24]=b"UzeSonic16"; h[46:55]=b"Antigrav "; ic=open("icon.raw","rb").read(); h[78:334]=bytes(((ic[i*3]&0xE0)>>5)|((ic[i*3+1]&0xE0)>>2)|(ic[i*3+2]&0xC0) for i in range(256)); struct.pack_into("<I",h,334,zlib.crc32(d)); h[0x152]=0x33; h[0x193]=0x30; h[0x199]=2; open("$(TARGET).uze","wb").write(h+d)'
	rm -f $(TARGET).bin

size: $(TARGET).elf
	$(SIZE) --format=avr --mcu=$(MCU) $(TARGET).elf

clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).hex $(TARGET).uze $(TARGET).bin src/assets_data.h

.PHONY: all size clean
