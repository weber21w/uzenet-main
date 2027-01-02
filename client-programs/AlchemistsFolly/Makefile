MCU     = atmega644
F_CPU   = 28636363UL
CC      = avr-gcc
OBJCOPY = avr-objcopy
SIZE    = avr-size

ALCH_BUILD_NUM ?= $(shell python3 -c 'import json; print(json.load(open("official-rom.json"))["build"])' 2>/dev/null || echo 1)

CFLAGS  = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -DALCH_BUILD_NUM=$(ALCH_BUILD_NUM)UL \
          -Os -mcall-prologues -fno-inline-small-functions -Wall -Wextra -std=c99 -ffunction-sections -fdata-sections $(EXTRA_CFLAGS)
ASFLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -x assembler-with-cpp
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections -Wl,--relax

SRCS_C  = src/main.c src/coproc_client.c src/snes_pad.c src/alch_net.c \
          src/alch_world.c src/alch_game.c src/alch_render.c
SRCS_S  = src/video_4bpp.S
OBJS    = $(SRCS_C:.c=.o) $(SRCS_S:.S=.o)

TARGET  = ALCHEMST

all: $(TARGET).hex $(TARGET).uze size

assets:
	python3 tools/gen_assets.py

src/assets_data.h: tools/gen_assets.py
	python3 tools/gen_assets.py

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(TARGET).uze: $(TARGET).elf
	$(OBJCOPY) -O binary -R .eeprom $< $(TARGET).bin
	python3 -c 'import struct,zlib; d=open("$(TARGET).bin","rb").read(); assert len(d)<=61440, f"ROM {len(d)} > 61440!"; h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; struct.pack_into("<I",h,8,len(d)); struct.pack_into("<H",h,12,2026); h[14:31]=b"Alchemists Folly\x00"; h[46:52]=b"UzeNet"; ic=open("icon.raw","rb").read(); h[78:334]=bytes(((ic[i*3]&0xE0)>>5)|((ic[i*3+1]&0xE0)>>2)|(ic[i*3+2]&0xC0) for i in range(256)); struct.pack_into("<I",h,334,zlib.crc32(d)); h[0x152]=0x33; h[0x193]=0x30; h[0x199]=2; open("$(TARGET).uze","wb").write(h+d)'
	rm -f $(TARGET).bin

src/%.o: src/%.c src/alch_config.h src/alch_game.h src/alch_net.h src/coproc_client.h src/snes_pad.h src/assets_data.h
	$(CC) $(CFLAGS) -c $< -o $@

src/%.o: src/%.S src/alch_config.h
	$(CC) $(ASFLAGS) -c $< -o $@

size: $(TARGET).elf
	$(SIZE) --format=avr --mcu=$(MCU) $(TARGET).elf

clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).hex $(TARGET).uze $(TARGET).bin

.PHONY: all assets size clean
