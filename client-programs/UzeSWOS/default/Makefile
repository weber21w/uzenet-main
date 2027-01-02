###############################################################################
# UzeSWOS 16-Color 4bpp Coprocessor Edition v2 (VM Zoom + Replay + UzeNet 2P)
#
# Builds single-file UzeSWOS.uze with bundled UZFILES1 SWOSCP.DAT trailer
# (160x112 16-color 4bpp SPI-RAM streaming + ESP8266 12 KiB/16 KiB VM renderer).
# Legacy non-coprocessor Makefile is preserved at Makefile.legacy.
###############################################################################

GAME   = UzeSWOS
MCU    = atmega644
TARGET = $(GAME).elf
CC     = avr-gcc
OBJCOPY = avr-objcopy
OBJDUMP = avr-objdump
PYTHON ?= python3
PACK_DAT = SWOSCP.DAT

COMMON = -mmcu=$(MCU)
CFLAGS = $(COMMON) -Wall -Wextra -Wno-unused-parameter -gdwarf-2 -std=gnu11
CFLAGS += -DF_CPU=28636360UL -DSWOS_COPROC_BUILD=1
CFLAGS += -DSWOS_VIEW_W=160u -DSWOS_VIEW_H=96u
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections -flto -fuse-linker-plugin
CFLAGS += -fomit-frame-pointer -mcall-prologues -fno-strict-aliasing
CFLAGS += -MMD -MP

ASMFLAGS = $(COMMON) -DF_CPU=28636360UL -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS  = $(COMMON) -Os -mcall-prologues -flto -fuse-linker-plugin --param inline-unit-growth=0 --param max-inline-insns-single=16 --param max-inline-insns-auto=8 -Wl,-Map=$(GAME).map -Wl,--gc-sections -Wl,--relax

INCLUDES = -I../coproc -I../network -I..

HEX_FLASH_FLAGS  = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS = \
	obj/swos_main.o \
	obj/video_4bpp.o \
	obj/spiram.o \
	obj/snes_pad.o \
	obj/swos_audio.o \
	obj/swos_sd.o \
	obj/swos_coproc.o \
	obj/swos_hud.o \
	obj/swos_render.o \
	obj/swos_replay.o \
	obj/swos_net.o \
	obj/un_minimal.o \
	obj/un_wire.o \
	obj/swos.o \
	obj/player_sprites.o

all: $(PACK_DAT) $(TARGET) check-budgets $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

obj:
	mkdir -p obj

$(PACK_DAT) ../coproc/swos_vm_syms.h: ../tools/gen_swos_coproc_pack.py ../coproc/vm/swos_vm.c ../coproc/swos_vm_iface.h ../player_sprites.c ../goalkeeper_sprites.c ../tactics_assets.c
	$(PYTHON) ../tools/gen_swos_coproc_pack.py --root .. --out-dat $(PACK_DAT)

obj/video_4bpp.o: ../coproc/video_4bpp.S | obj
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

obj/swos_main.o: ../coproc/swos_main.c ../coproc/swos_config.h ../coproc/swos_coproc.h ../coproc/swos_render.h ../coproc/swos_replay.h ../coproc/swos_hud.h ../coproc/swos_sd.h ../coproc/swos_audio.h ../network/swos_net.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/spiram.o: ../coproc/spiram.c ../coproc/spiram.h ../coproc/swos_config.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/snes_pad.o: ../coproc/snes_pad.c ../coproc/snes_pad.h ../coproc/swos_config.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/swos_audio.o: ../coproc/swos_audio.c ../coproc/swos_audio.h ../coproc/swos_config.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/swos_sd.o: ../coproc/swos_sd.c ../coproc/swos_sd.h ../coproc/swos_config.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/swos_coproc.o: ../coproc/swos_coproc.c ../coproc/swos_coproc.h ../coproc/swos_vm_syms.h ../coproc/uzenet_coproc.h ../coproc/swos_config.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/swos_hud.o: ../coproc/swos_hud.c ../coproc/swos_hud.h ../coproc/swos_config.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/swos_render.o: ../coproc/swos_render.c ../coproc/swos_render.h ../coproc/swos_vm_iface.h ../coproc/swos_config.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/swos_replay.o: ../coproc/swos_replay.c ../coproc/swos_replay.h ../coproc/swos_vm_iface.h ../coproc/swos_config.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/swos_net.o: ../network/swos_net.c ../network/swos_net.h ../network/un_minimal.h ../network/un_cancel.h ../coproc/swos_config.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/un_minimal.o: ../network/un_minimal.c ../network/un_minimal.h ../network/un_wire.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/un_wire.o: ../network/un_wire.c ../network/un_wire.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/swos.o: ../swos.c ../swos.h ../uzeswos_config.h ../teamdb.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

obj/player_sprites.o: ../player_sprites.c ../player_sprites.h | obj
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS) Makefile
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

%.hex: $(TARGET)
	$(OBJCOPY) -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-$(OBJCOPY) $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	$(OBJDUMP) -h -S $< > $@

check-budgets: $(TARGET)
	@prog=`avr-size -A $(TARGET) | awk '$$1==".text" || $$1==".data" || $$1==".bootloader" {n+=$$2} END{print n+0}'`; \
	 if test $$prog -gt 61440; then echo "ERROR: program $$prog > 61440 B"; exit 1; fi; \
	 echo "Program budget: $$prog / 61440 B ($$((61440-prog)) free)"
	@used=`avr-size -A $(TARGET) | awk '$$1==".data" || $$1==".bss" || $$1==".noinit" {n+=$$2} END{print n+0}'`; \
	 free=$$((4096-used)); \
	 echo "Static SRAM: $$used / 4096 B ($$free B stack headroom)"; \
	 if test $$free -lt 512; then echo "ERROR: static SRAM headroom $$free < 512 B"; exit 1; fi

%.uze: $(TARGET) $(PACK_DAT) check-budgets
	$(OBJCOPY) -O binary $(HEX_FLASH_FLAGS) $(TARGET) $(GAME).bin
	$(PYTHON) -c 'import struct,zlib,pathlib; d=pathlib.Path("$(GAME).bin").read_bytes(); assert 0<len(d)<=61440, f"ROM {len(d)} > 61440"; h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; h[7]=0; struct.pack_into("<I",h,8,len(d)); struct.pack_into("<H",h,12,2026); h[14:22]=b"UzeSWOS\0"; h[46:72]=b"SWOS V2 VM+Zoom+Replay+2P\0"; ic=open("../icon.raw","rb").read(); h[78:334]=bytes(((ic[i*3]&0xE0)>>5)|((ic[i*3+1]&0xE0)>>2)|(ic[i*3+2]&0xC0) for i in range(256)); struct.pack_into("<I",h,334,zlib.crc32(d)); h[0x152]=0x33; h[0x193]=0x30; h[0x199]=2; pathlib.Path("$@").write_bytes(bytes(h)+d)'
	$(PYTHON) ../tools/gen_swos_coproc_pack.py --root .. --out-dat $(PACK_DAT) --bundle-uze $@
	rm -f $(GAME).bin

size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

clean:
	-rm -rf obj $(GAME).elf $(GAME).hex $(GAME).bin $(GAME).eep $(GAME).lss $(GAME).map $(GAME).uze $(PACK_DAT)

.PHONY: all clean size check-budgets
-include $(wildcard obj/*.d)
