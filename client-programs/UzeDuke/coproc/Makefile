######################################################################
# UzeDuke Coprocessor + UzeNet v4 Edition (256-Color RGB332 Portal 3D)
######################################################################
MCU      = atmega644
F_CPU    = 28636360UL
CC       = avr-gcc
OBJCOPY  = avr-objcopy
SIZE     = avr-size

UZEDUKE_BUILD_NUM ?= 2026122303

CFLAGS   = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -DUZEDUKE_BUILD_NUM=$(UZEDUKE_BUILD_NUM)UL \
           -Os -mcall-prologues -Wall -Wextra -Wno-unused-parameter -std=gnu11 \
           -ffunction-sections -fdata-sections -fomit-frame-pointer -fno-strict-aliasing \
           -I. -I../network $(EXTRA_CFLAGS)
ASFLAGS  = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -x assembler-with-cpp
LDFLAGS  = -mmcu=$(MCU) -Wl,--gc-sections

SRCS_C   = main.c spiram.c sd_pack.c snes_pad.c duke_coproc.c \
           duke_audio.c duke_hud.c duke_game.c \
           ../network/DukeNet.c ../network/un_minimal.c ../network/un_wire.c
SRCS_S   = video_ccc.S
OBJS     = $(SRCS_C:.c=.o) $(SRCS_S:.S=.o)

TARGET   = UZEDUKE

all: $(TARGET).hex $(TARGET).uze size

assets:
	python3 ../tools/gen_uzeduke_assets.py

UZEDUKE.DAT: ../tools/gen_uzeduke_pack.py ../maps/build_map_e1l1.h
	python3 ../tools/gen_uzeduke_pack.py --maps-dir ../maps --music-dir ../music_adpcm --out-dat UZEDUKE.DAT

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(TARGET).uze: $(TARGET).elf UZEDUKE.DAT
	$(OBJCOPY) -O binary -R .eeprom $< $(TARGET).bin
	python3 -c 'import struct,zlib; d=open("$(TARGET).bin","rb").read(); assert len(d)<=61440, f"ROM {len(d)} > 61440!"; h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; struct.pack_into("<I",h,8,len(d)); struct.pack_into("<H",h,12,2026); h[14:21]=b"UzeDuke"; h[46:53]=b"UzeDuke"; struct.pack_into("<I",h,334,zlib.crc32(d)); h[0x152]=0x33; h[0x193]=0x30; h[0x199]=2; open("$(TARGET).uze","wb").write(h+d)'
	python3 ../tools/gen_uzeduke_pack.py --maps-dir ../maps --music-dir ../music_adpcm --out-dat UZEDUKE.DAT --bundle-uze $(TARGET).uze
	rm -f $(TARGET).bin

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(ASFLAGS) -c $< -o $@

size: $(TARGET).elf
	$(SIZE) --format=avr --mcu=$(MCU) $(TARGET).elf

clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).hex $(TARGET).uze $(TARGET).bin

.PHONY: all assets size clean
