MCU     = atmega644
F_CPU   = 28636363UL
CC      = avr-gcc
OBJCOPY = avr-objcopy
SIZE    = avr-size

CFLAGS  = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -Wall -Wextra -std=c99 -ffunction-sections -fdata-sections $(EXTRA_CFLAGS)
ASFLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -x assembler-with-cpp
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections

# COPROC_BACKEND=uzenet (native cuzebox-ex AT+UNMUX + AT+COPROC + COPROC_CMD_UMX_IO)
# COPROC_BACKEND=uart   (raw binary UART burst bridge)
COPROC_BACKEND ?= uzenet

ifeq ($(COPROC_BACKEND),uzenet)
CFLAGS  += -DCOPROC_BACKEND_UZENET
COPROC_SRC = src/coproc_uzenet.c
else
COPROC_SRC = src/coproc_uart.c
endif

SRCS_C  = src/main.c src/spiram_ring.c src/uart_burst.c src/adpcm_avr.c src/stream_decoder.c src/snes_pad.c src/ctrl_client.c $(COPROC_SRC) src/ui_menu.c
SRCS_S  = src/video_ccc.S
OBJS    = $(SRCS_C:.c=.o) $(SRCS_S:.S=.o)

TARGET  = uzenettube

all: $(TARGET).hex $(TARGET).uze size

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(TARGET).uze: $(TARGET).elf
	$(OBJCOPY) -O binary -R .eeprom $< $(TARGET).bin
	python3 -c 'import struct,zlib; d=open("$(TARGET).bin","rb").read(); h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; struct.pack_into("<I",h,8,len(d)); struct.pack_into("<H",h,12,2026); h[14:24]=b"UzenetTube"; h[46:56]=b"UzenetTube"; ic=open("../icon.raw","rb").read(); h[78:334]=bytes(((ic[i*3]&0xE0)>>5)|((ic[i*3+1]&0xE0)>>2)|(ic[i*3+2]&0xC0) for i in range(256)); struct.pack_into("<I",h,334,zlib.crc32(d)); h[0x152]=0x33; h[0x193]=0x30; h[0x199]=2; open("$(TARGET).uze","wb").write(h+d)'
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
