MCU     = atmega644
F_CPU   = 28636363UL
CC      = avr-gcc
OBJCOPY = avr-objcopy
SIZE    = avr-size

UZEDOOM_BUILD_NUM ?= 19

CFLAGS  = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -DUZEDOOM_BUILD_NUM=$(UZEDOOM_BUILD_NUM)UL \
          -Os -mcall-prologues -Wall -Wextra -std=c99 -ffunction-sections -fdata-sections $(EXTRA_CFLAGS)
ASFLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -x assembler-with-cpp
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections

SRCS_C  = src/main.c src/spiram.c src/sd_pack.c src/snes_pad.c src/coproc_link.c \
          src/doom_audio.c src/doom_hud.c src/doom_game.c
SRCS_S  = src/video_4bpp.S
OBJS    = $(SRCS_C:.c=.o) $(SRCS_S:.S=.o)

TARGET  = UZEDOOM

all: $(TARGET).hex $(TARGET).uze size

assets:
	python3 tools/gen_uzedoom_map.py ../DoomNew/maps/doom_map_e1m1.h src/doom_map_e1m1.h
	python3 tools/gen_uzedoom_assets.py

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(TARGET).uze: $(TARGET).elf UZEDOOM.DAT
	$(OBJCOPY) -O binary -R .eeprom $< $(TARGET).bin
	python3 -c 'import struct,zlib; d=open("$(TARGET).bin","rb").read(); assert len(d)<=61440, f"ROM {len(d)} > 61440!"; h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; struct.pack_into("<I",h,8,len(d)); struct.pack_into("<H",h,12,2026); h[14:21]=b"UzeDoom"; h[46:53]=b"UzeDoom"; ic=open("icon.raw","rb").read(); h[78:334]=bytes(((ic[i*3]&0xE0)>>5)|((ic[i*3+1]&0xE0)>>2)|(ic[i*3+2]&0xC0) for i in range(256)); struct.pack_into("<I",h,334,zlib.crc32(d)); h[0x152]=0x33; h[0x193]=0x30; h[0x199]=2; open("$(TARGET).uze","wb").write(h+d)'
	python3 tools/gen_uzedoom_pack.py --maps-dir ../DoomNew/maps --assets-dir assets_bin --music-dir music_adpcm --music-div 3 --out-dat UZEDOOM.DAT --bundle-uze $(TARGET).uze
	rm -f $(TARGET).bin

UZEDOOM.DAT: tools/gen_uzedoom_pack.py
	python3 tools/gen_uzedoom_pack.py --maps-dir ../DoomNew/maps --assets-dir assets_bin --music-dir music_adpcm --music-div 3 --out-dat UZEDOOM.DAT

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

src/%.o: src/%.S
	$(CC) $(ASFLAGS) -c $< -o $@

size: $(TARGET).elf
	$(SIZE) --format=avr --mcu=$(MCU) $(TARGET).elf

clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).hex $(TARGET).uze $(TARGET).bin

.PHONY: all assets size clean
