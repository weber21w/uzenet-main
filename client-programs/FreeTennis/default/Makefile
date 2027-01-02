############################################################
# FreeTennis 16-Color 4bpp Coprocessor Edition
# (160x168 SPI-RAM 4bpp + True 3D Stadium + ADPCM + UzeNet v4)
############################################################

PROJECT = FreeTennis
GAME = FreeTennis
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
OBJCOPY = avr-objcopy
OBJDUMP = avr-objdump
INFO = ../gameinfo.properties

PYTHON ?= python3
ASSET_PACK = ../data/FREETEN.DAT
SRAM_BYTES ?= 4096
STACK_RESERVE ?= 512
FT_ROM_BUILD ?= 2026122401

COMMON = -mmcu=$(MCU)

CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -Wno-unused-parameter -gdwarf-2 -std=gnu11
CFLAGS += -DF_CPU=28636360UL -DFT_COPROC_BUILD=1 -DFT_ROM_BUILD=$(FT_ROM_BUILD)UL
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections
CFLAGS += -fomit-frame-pointer -mcall-prologues -fno-strict-aliasing
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d

ASMFLAGS = $(COMMON)
ASMFLAGS += -DF_CPU=28636360UL -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,--gc-sections

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS = ft_main.o video_4bpp.o spiram.o snes_pad.o ft_audio.o \
          ft_sd_pack.o ft_coproc.o ft_hud.o ft_render3d.o \
          TennisInput.o TennisPhysics.o TennisProfiles.o TennisPlay.o TennisAI.o \
          FreeTennisNet.o un_minimal.o un_wire.o

INCLUDES = -I../coproc -I../network -I..

all: $(ASSET_PACK) $(TARGET) verify-sram $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

$(ASSET_PACK) ../coproc/ft_sfx_data.h: ../tools/gen_freetennis_assets.py
	$(PYTHON) ../tools/gen_freetennis_assets.py --root ..

ft_main.o: ../coproc/ft_main.c ../coproc/ft_config.h ../coproc/ft_sfx_data.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

video_4bpp.o: ../coproc/video_4bpp.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

spiram.o: ../coproc/spiram.c ../coproc/spiram.h ../coproc/ft_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

snes_pad.o: ../coproc/snes_pad.c ../coproc/snes_pad.h ../coproc/ft_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ft_audio.o: ../coproc/ft_audio.c ../coproc/ft_audio.h ../coproc/ft_sfx_data.h ../coproc/ft_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ft_sd_pack.o: ../coproc/ft_sd_pack.c ../coproc/ft_sd_pack.h ../coproc/ft_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ft_coproc.o: ../coproc/ft_coproc.c ../coproc/ft_coproc.h ../coproc/uzenet_coproc.h ../coproc/ft_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ft_hud.o: ../coproc/ft_hud.c ../coproc/ft_hud.h ../coproc/ft_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ft_render3d.o: ../coproc/ft_render3d.c ../coproc/ft_render3d.h ../coproc/ft_coproc.h ../coproc/ft_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

TennisInput.o: ../TennisInput.c ../TennisTypes.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

TennisPhysics.o: ../TennisPhysics.c ../TennisTypes.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

TennisProfiles.o: ../TennisProfiles.c ../TennisTypes.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

TennisPlay.o: ../TennisPlay.c ../TennisTypes.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

TennisAI.o: ../TennisAI.c ../TennisTypes.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

FreeTennisNet.o: ../network/FreeTennisNet.c ../network/FreeTennisNet.h ../network/un_minimal.h ../network/un_wire.h ../network/un_cancel.h ../network/uzenet_rom_identity.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

un_minimal.o: ../network/un_minimal.c ../network/un_minimal.h ../network/un_wire.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

un_wire.o: ../network/un_wire.c ../network/un_wire.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(OBJECTS): Makefile

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	$(OBJCOPY) -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-$(OBJCOPY) $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	$(OBJDUMP) -h -S $< > $@

%.uze: $(TARGET) $(ASSET_PACK) $(INFO) verify-sram
	$(OBJCOPY) -O binary $(HEX_FLASH_FLAGS) $(TARGET) $(GAME).bin
	$(PYTHON) -c 'import struct,zlib,pathlib; d=pathlib.Path("$(GAME).bin").read_bytes(); assert 0<len(d)<=61440, f"ROM {len(d)} > 61440"; h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; h[7]=0; struct.pack_into("<I",h,8,len(d)); struct.pack_into("<H",h,12,2026); h[14:24]=b"FreeTennis"; h[46:75]=b"Maurizio Colucci / Lee Weber\0"; ic=open("../icon.raw","rb").read(); h[78:334]=bytes(((ic[i*3]&0xE0)>>5)|((ic[i*3+1]&0xE0)>>2)|(ic[i*3+2]&0xC0) for i in range(256)); struct.pack_into("<I",h,334,zlib.crc32(d)); h[0x152]=0x33; h[0x193]=0x30; h[0x199]=2; pathlib.Path("$@").write_bytes(bytes(h)+d)'
	$(PYTHON) ../tools/gen_freetennis_assets.py --root .. --bundle-uze $@
	rm -f $(GAME).bin

verify-sram: $(TARGET)
	$(PYTHON) -c 'import subprocess,sys; out=subprocess.check_output(["avr-size","--format=berkeley","$(TARGET)"],text=True).splitlines()[1].split(); text,data,bss=int(out[0]),int(out[1]),int(out[2]); prog=text+data; sram=data+bss; free=$(SRAM_BYTES)-sram; print(f"Flash: {prog} B / 61440 B ({prog*100/61440:.1f}%), SRAM: {sram} B / $(SRAM_BYTES) B ({free} B free stack)"); assert prog<=61440, f"Flash overflow: {prog}"; assert free>=$(STACK_RESERVE), f"Low stack headroom: {free} B < $(STACK_RESERVE) B"'

size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

.PHONY: all clean verify-sram size
clean:
	-rm -rf $(OBJECTS) $(GAME).elf $(GAME).hex $(GAME).bin $(GAME).eep \
		$(GAME).lss $(GAME).map $(GAME).uze dep

-include $(shell mkdir -p dep 2>/dev/null) $(wildcard dep/*)
