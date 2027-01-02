############################################################
# ArduGolf Coprocessor Edition (256-Color 3D + Music + UzeNet v4)
############################################################

PROJECT = ArduGolf
GAME = ArduGolf
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
OBJCOPY = avr-objcopy
OBJDUMP = avr-objdump
INFO = ../gameinfo.properties

PYTHON ?= python3
HOSTCC ?= cc
COURSE_PACK = ../data/ArduGolfCourses.dat
COPROC_PACK = ../data/ARDUGOLF.DAT
COURSE_SOURCE = ../tools/ArduGolf_course_source.inc
COURSE_BUILDER = ../tools/build_course_pack.host
SFX_VERIFIER = ../tools/verify_sfx.host
SAVE_VERIFIER = ../tools/verify_save_journal.host
CONTROL_VERIFIER = ../tools/verify_controls.host
RESUME_VERIFIER = ../tools/verify_round_resume.host
PHYSICS_VERIFIER = ../tools/verify_physics_watchdog.host
TITLE_VERIFIER = ../tools/verify_title_menu.host
SRAM_BYTES ?= 4096
STACK_RESERVE ?= 512
AG_ROM_BUILD ?= 2026122401

COMMON = -mmcu=$(MCU)

CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -Wno-unused-parameter -gdwarf-2 -std=gnu11
CFLAGS += -DF_CPU=28636360UL -DAG_COPROC_BUILD=1 -DAG_ROM_BUILD=$(AG_ROM_BUILD)UL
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

OBJECTS = ag_main.o video_ccc.o ag_spiram.o snes_pad.o ag_audio.o \
          ag_sd_pack.o ag_coproc.o ag_hud.o ag_render3d.o \
          ArduGolfNet.o un_minimal.o un_wire.o

INCLUDES = -I../coproc -I../network -I../data -I..

all: verify-renderer verify-multicourse verify-network $(COURSE_PACK) $(COPROC_PACK) verify-course-pack verify-sfx verify-save verify-resume verify-controls verify-physics verify-title $(TARGET) verify-sram $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

$(COURSE_PACK): ../tools/build_course_pack.c $(COURSE_SOURCE) ../tools/build_catalog.py ../tools/verify_course_pack.py ../tools/courses.json $(wildcard ../tools/upstream/*.bin)
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -Os -I../tools \
		../tools/build_course_pack.c -o $(COURSE_BUILDER)
	$(COURSE_BUILDER) ArduGolfClassic.dat
	$(PYTHON) ../tools/build_catalog.py --classic ArduGolfClassic.dat --output $(COURSE_PACK)

$(COPROC_PACK): $(COURSE_PACK) ../tools/gen_ardugolf_assets.py
	$(PYTHON) ../tools/gen_ardugolf_assets.py --root ..

../coproc/ag_textures.h ../coproc/ag_sfx_data.h: $(COPROC_PACK)
	@test -f $@ || $(PYTHON) ../tools/gen_ardugolf_assets.py --root ..

verify-course-pack: $(COURSE_PACK)
	$(PYTHON) ../tools/verify_course_pack.py --pack $(COURSE_PACK)
	$(PYTHON) ../tools/verify_catalog.py

verify-sfx: ../tools/verify_sfx.c ../data/ArduGolfSounds.inc
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -Os \
		../tools/verify_sfx.c -o $(SFX_VERIFIER)
	$(SFX_VERIFIER)

verify-save: ../tools/verify_save_journal.c ../data/ArduGolfSaveFormat.h
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -Os \
		../tools/verify_save_journal.c -o $(SAVE_VERIFIER)
	$(SAVE_VERIFIER)

verify-resume: ../tools/verify_round_resume.c ../data/ArduGolfResumeFormat.h \
               ../data/ArduGolfSaveFormat.h
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -Os \
		../tools/verify_round_resume.c -o $(RESUME_VERIFIER)
	$(RESUME_VERIFIER)

verify-controls: ../tools/verify_controls.c ../data/ArduGolfControl.h
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -Os \
		../tools/verify_controls.c -o $(CONTROL_VERIFIER)
	$(CONTROL_VERIFIER)

verify-physics: ../tools/verify_physics_watchdog.c ../data/ArduGolfPhysics.h
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -Os \
		../tools/verify_physics_watchdog.c -o $(PHYSICS_VERIFIER)
	$(PHYSICS_VERIFIER)

verify-title: ../tools/verify_title_menu.c ../data/ArduGolfTitleMenu.h
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -Os \
		../tools/verify_title_menu.c -o $(TITLE_VERIFIER)
	$(TITLE_VERIFIER)

verify-multicourse:
	ASAN_OPTIONS=detect_leaks=0 $(PYTHON) ../tools/verify_multicourse.py

verify-renderer:
	$(PYTHON) ../tools/verify_renderer.py

verify-network: ../tools/verify_network.c ../network/ArduGolfNet.c ../data/ArduGolfMatch.h
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -Wno-stringop-overflow -fsanitize=address,undefined -I../tools/host_include \
		../tools/verify_network.c ../network/un_minimal.c ../network/un_wire.c -o ../tools/verify_network.host
	ASAN_OPTIONS=detect_leaks=0 ../tools/verify_network.host

../network/compat.h: ../tools/build_compat.py $(COURSE_PACK) $(COPROC_PACK) Makefile \
                     $(wildcard ../coproc/*.c ../coproc/*.h ../coproc/*.S ../data/*.h ../data/*.inc ../network/*.c ../network/un_*.h) \
                     ../network/ArduGolfNet.h ../network/uzenet_rom_identity.h
	$(PYTHON) ../tools/build_compat.py

ag_main.o: ../coproc/ag_main.c ../network/compat.h ../coproc/ag_config.h ../coproc/ag_audio.h ../coproc/ag_coproc.h ../coproc/ag_hud.h ../coproc/ag_render3d.h ../coproc/ag_sd_pack.h ../coproc/snes_pad.h ../coproc/spiram.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

video_ccc.o: ../coproc/video_ccc.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

ag_spiram.o: ../coproc/spiram.c ../coproc/spiram.h ../coproc/ag_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

snes_pad.o: ../coproc/snes_pad.c ../coproc/snes_pad.h ../coproc/ag_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ag_audio.o: ../coproc/ag_audio.c ../coproc/ag_audio.h ../coproc/ag_sfx_data.h ../coproc/ag_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ag_sd_pack.o: ../coproc/ag_sd_pack.c ../coproc/ag_sd_pack.h ../coproc/ag_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ag_coproc.o: ../coproc/ag_coproc.c ../coproc/ag_coproc.h ../coproc/uzenet_coproc.h ../coproc/ag_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ag_hud.o: ../coproc/ag_hud.c ../coproc/ag_hud.h ../coproc/ag_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ag_render3d.o: ../coproc/ag_render3d.c ../coproc/ag_render3d.h ../coproc/ag_coproc.h ../coproc/ag_config.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

ArduGolfNet.o: ../network/ArduGolfNet.c ../network/ArduGolfNet.h ../network/un_minimal.h ../network/un_wire.h ../network/un_cancel.h ../network/uzenet_rom_identity.h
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

%.uze: $(TARGET) $(COPROC_PACK) $(INFO) verify-sram verify-course-pack
	$(OBJCOPY) -O binary $(HEX_FLASH_FLAGS) $(TARGET) $(GAME).bin
	$(PYTHON) -c 'import struct,zlib,pathlib; d=pathlib.Path("$(GAME).bin").read_bytes(); assert 0<len(d)<=61440, f"ROM {len(d)} > 61440"; h=bytearray(512); h[:6]=b"UZEBOX"; h[6]=1; h[7]=0; struct.pack_into("<I",h,8,len(d)); struct.pack_into("<H",h,12,2026); h[14:22]=b"ArduGolf"; h[46:70]=b"tiberiusbrown/Lee Weber\0"; ic=open("../icon.raw","rb").read(); h[78:334]=bytes(((ic[i*3]&0xE0)>>5)|((ic[i*3+1]&0xE0)>>2)|(ic[i*3+2]&0xC0) for i in range(256)); struct.pack_into("<I",h,334,zlib.crc32(d)); h[0x152]=0x33; h[0x193]=0x30; h[0x199]=2; pathlib.Path("$@").write_bytes(bytes(h)+d)'
	$(PYTHON) ../tools/gen_ardugolf_assets.py --root .. --bundle-uze $@
	rm -f $(GAME).bin
	$(PYTHON) ../tools/verify_course_pack.py --pack $(COURSE_PACK) --uze $@

verify-sram: $(TARGET)
	$(PYTHON) ../tools/check_sram.py --elf $(TARGET) --avr-size avr-size \
		--sram $(SRAM_BYTES) --stack-reserve $(STACK_RESERVE)

size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)

.PHONY: all clean verify-renderer verify-multicourse verify-network verify-sram verify-course-pack verify-sfx verify-save verify-resume verify-controls verify-physics verify-title size
clean:
	-rm -rf $(OBJECTS) $(GAME).elf $(GAME).hex $(GAME).bin $(GAME).eep \
		$(GAME).lss $(GAME).map $(GAME).uze ArduGolfClassic.dat dep $(COURSE_BUILDER) $(SFX_VERIFIER) \
		$(SAVE_VERIFIER) $(RESUME_VERIFIER) $(CONTROL_VERIFIER) $(PHYSICS_VERIFIER) $(TITLE_VERIFIER) ../tools/verify_network.host

-include $(shell mkdir -p dep 2>/dev/null) $(wildcard dep/*)
