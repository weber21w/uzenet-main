# coproc.mk - 3D Billiards Coprocessor Edition (256-color RGB332 4x4 CCC + COPROC_FB_OP_SPHERE_Z)
PROJECT = 3dBilliards
GAME    = 3dBilliards
MCU     = atmega644
CC      = avr-gcc
OBJCOPY = avr-objcopy
SIZE    = avr-size

UZEBIN_DIR ?= ../build/bin/

OPTS    = -DF_CPU=28636360UL -DPOOL_COPROC_3D=1 -DPOOL_UZENET=1 \
          -DPOOL_COMPACT_MODE13=1 -DPOOL_ROM_ONLY_BALL_RENDERER=1 \
          -DPOOL_USE_INTERNAL_STRIPE_ATLAS=0 -DPOOL_SPI_BITMAP=0 \
          -DPHYSICS_MAX_SUBSTEPS=8 -DSCREEN_TILES_V=17

CFLAGS  = -mmcu=$(MCU) -Os -mcall-prologues -Wall -Wextra -std=gnu99 \
          -fsigned-char -ffunction-sections -fdata-sections -gdwarf-2 \
          $(OPTS) -I../coproc -I.. -I../network/vendor
ASFLAGS = -mmcu=$(MCU) -x assembler-with-cpp $(OPTS) -I../coproc -I..
LDFLAGS = -mmcu=$(MCU) -Os -mcall-prologues -Wl,--gc-sections,-Map=$(GAME).map

C_OBJS  = pool_ccc_main.o pool_spiram.o pool_ccc_audio.o pool_pad.o \
          pool_coproc_link.o pool_ccc_hud.o pool_3d_render.o pool_net_coproc.o \
          uze_billiards.o pool_math_tables.o pool_net.o
S_OBJS  = video_ccc.o fixed_mul.o un_minimal_avr.o
OBJECTS = $(C_OBJS) $(S_OBJS)

.PHONY: all uzenet clean size

all: $(GAME).uze size
uzenet: all

pool_ccc_main.o pool_spiram.o pool_ccc_audio.o pool_pad.o pool_coproc_link.o pool_ccc_hud.o pool_3d_render.o pool_net_coproc.o: %.o: ../coproc/%.c
	$(CC) $(CFLAGS) -c $< -o $@

uze_billiards.o pool_math_tables.o pool_net.o: %.o: ../%.c
	$(CC) $(CFLAGS) -c $< -o $@

video_ccc.o: ../coproc/video_ccc.S
	$(CC) $(ASFLAGS) -c $< -o $@

fixed_mul.o: ../fixed_mul.S
	$(CC) $(ASFLAGS) -c $< -o $@

un_minimal_avr.o: ../network/vendor/un_minimal_avr.S
	$(CC) $(ASFLAGS) -c $< -o $@

$(GAME).elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

$(GAME).hex: $(GAME).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(GAME).uze: $(GAME).elf
	$(OBJCOPY) -O binary -R .eeprom $< $(GAME).bin
	python3 -c 'import struct,zlib; d=open("$(GAME).bin","rb").read(); assert len(d)<=61440, f"ROM {len(d)} > 61440!"; h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; struct.pack_into("<I",h,8,len(d)); struct.pack_into("<H",h,12,2026); h[14:25]=b"3DBilliards"; h[46:52]=b"UzeNet"; ic=open("../icon.raw","rb").read(); h[78:334]=bytes(((ic[i*3]&0xE0)>>5)|((ic[i*3+1]&0xE0)>>2)|(ic[i*3+2]&0xC0) for i in range(256)); struct.pack_into("<I",h,334,zlib.crc32(d)); h[0x152]=0x33; h[0x193]=0x30; h[0x199]=2; open("$(GAME).uze","wb").write(h+d); print(f"Built $(GAME).uze: {len(d)} B Flash ({len(d)*100.0/61440:.1f}%), {len(h)+len(d)} B total")'
	rm -f $(GAME).bin

size: $(GAME).elf
	$(SIZE) -C --mcu=$(MCU) $<

clean:
	rm -f *.o *.elf *.hex *.uze *.bin *.map
