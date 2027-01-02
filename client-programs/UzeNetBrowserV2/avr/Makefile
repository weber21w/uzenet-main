MCU     = atmega644
F_CPU   = 28636363UL
CC      = avr-gcc
OBJCOPY = avr-objcopy
SIZE    = avr-size

CFLAGS  = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -DCOPROC_BACKEND_UZENET -Os -Wall -Wextra -std=c99 -ffunction-sections -fdata-sections $(EXTRA_CFLAGS)
ASFLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -x assembler-with-cpp
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections

SRCS_C  = src/main.c src/spiram_ring.c src/uart_burst.c src/adpcm_avr.c src/stream_decoder.c src/snes_pad.c src/coproc_uzenet.c src/browser_ui.c
SRCS_S  = src/video_ccc.S
OBJS    = $(SRCS_C:.c=.o) $(SRCS_S:.S=.o)

TARGET  = UzeNetBrowserV2

all: $(TARGET).hex $(TARGET).uze size

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(TARGET).uze: $(TARGET).elf
	$(OBJCOPY) -O binary -R .eeprom $< $(TARGET).bin
	python3 -c 'import struct,zlib,sys; d=open("$(TARGET).bin","rb").read(); assert len(d)<=61440, f"ROM {len(d)} > 61440 Bootloader limit!"; h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; struct.pack_into("<I",h,8,len(d)); struct.pack_into("<H",h,12,2026); name=b"UzeNetBrowser v2"; auth=b"UzeNet"; h[14:14+len(name)]=name; h[46:46+len(auth)]=auth; ic=open("../icon.raw","rb").read(); h[78:334]=bytes(((ic[i*3]&0xE0)>>5)|((ic[i*3+1]&0xE0)>>2)|(ic[i*3+2]&0xC0) for i in range(256)); struct.pack_into("<I",h,334,zlib.crc32(d)); h[0x152]=0x33; h[0x193]=0x30; h[0x199]=2; open("$(TARGET).uze","wb").write(h+d); print(f"Built $(TARGET).uze ({len(d)} B Flash, {len(h)+len(d)} B total)")'
	rm -f $(TARGET).bin

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

src/%.o: src/%.S
	$(CC) $(ASFLAGS) -c $< -o $@

size: $(TARGET).elf
	$(SIZE) --format=avr --mcu=$(MCU) $(TARGET).elf

clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).hex $(TARGET).uze $(TARGET).bin

.PHONY: all size clean
