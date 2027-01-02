MCU     = atmega644
F_CPU   = 28636363UL
CC      = avr-gcc
OBJCOPY = avr-objcopy
SIZE    = avr-size

CFLAGS  = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -Wall -Wextra -std=c99 -ffunction-sections -fdata-sections
ASFLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -x assembler-with-cpp
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections

SRCS_C  = src/main.c src/coproc_client.c src/uzenet_coop.c src/game.c
SRCS_S  = src/video_4bpp.S src/bootlib.s
OBJS    = $(SRCS_C:.c=.o) $(SRCS_S:.S=.o)
OBJS   := $(OBJS:.s=.o)

TARGET  = STOFRAGE
PACK    = build/SOR3DATA.BIN
ICON    = build/icon_16x16.raw

all: $(TARGET).UZE size

assets:
	python3 tools/extract_sor3_assets.py

icon:
	python3 tools/gen_icon.py

$(PACK):
	python3 tools/extract_sor3_assets.py

$(ICON):
	python3 tools/gen_icon.py

src/main.o: src/main.c src/coproc_client.h src/uzenet_coop.h src/game.h
	$(CC) $(CFLAGS) -c $< -o $@

src/coproc_client.o: src/coproc_client.c src/coproc_client.h src/sor3_pack_meta.h src/bootlib.h src/un_coproc_boot.h
	$(CC) $(CFLAGS) -c $< -o $@

src/uzenet_coop.o: src/uzenet_coop.c src/uzenet_coop.h src/coproc_client.h
	$(CC) $(CFLAGS) -c $< -o $@

src/game.o: src/game.c src/game.h src/coproc_client.h src/uzenet_coop.h src/sor3_pack_meta.h
	$(CC) $(CFLAGS) -c $< -o $@

src/video_4bpp.o: src/video_4bpp.S
	$(CC) $(ASFLAGS) -c $< -o $@

src/bootlib.o: src/bootlib.s
	$(CC) $(ASFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

# Build standard Uzebox Packrom .UZE with 16x16 RGB332 icon (0x4E..0x14D) and
# embedded dependency=SOR3DATA.BIN at exact offset 61,952 (SD sector 121)!
# Peripheral flags: psupport=0x30 (SPI RAM | ESP8266), pdefault=0x30, spiRamBanks=2 (128 KiB)!
$(TARGET).UZE: $(TARGET).elf $(PACK) $(ICON)
	mkdir -p build
	$(OBJCOPY) -O binary -R .eeprom $< build/$(TARGET).bin
	python3 -c 'import struct,zlib; b=open("build/$(TARGET).bin","rb").read(); dep=open("$(PACK)","rb").read(); ic=open("$(ICON)","rb").read(); assert len(b)<=61440, f"Flash overflow: {len(b)}"; assert len(ic)==256, f"Bad icon size: {len(ic)}"; h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; h[7]=0; struct.pack_into("<I",h,8,len(b)); struct.pack_into("<H",h,12,2027); h[14:32]=b"Streets of Rage 3\x00"; h[46:55]=b"UzeSoR3  "; h[0x4E:0x14E]=ic; struct.pack_into("<I",h,0x14E,zlib.crc32(b)&0xFFFFFFFF); h[0x152]=0x30; h[0x193]=0x30; struct.pack_into("<I",h,0x195,len(dep)); h[0x199]=2; pad=b"\xff"*(61440-len(b)); open("$(TARGET).UZE","wb").write(h+b+pad+dep); print(f"Packed $(TARGET).UZE: prog={len(b)}B + icon=256B + dep={len(dep)}B = {512+61440+len(dep)}B")'

size: $(TARGET).elf
	$(SIZE) --format=avr --mcu=$(MCU) $(TARGET).elf

clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).hex $(TARGET).UZE build/$(TARGET).bin

.PHONY: all assets icon size clean
