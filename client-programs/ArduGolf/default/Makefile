############################
# ArduGolf Uzebox / Mode 23
############################

PROJECT = ArduGolf
GAME = ArduGolf
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO = ../gameinfo.properties

KERNEL_DIR = ../../../kernel
UZEBIN_DIR ?= ../../../bin/
PYTHON ?= python3
HOSTCC ?= cc
COURSE_PACK = ../data/ArduGolfCourses.dat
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

# Mode 23 supplies a 128x64 1bpp Arduboy-compatible draw buffer.
# ARDUINO removes desktop-only helpers; the AVR math fast paths are enabled.
KERNEL_OPTIONS = -DVIDEO_MODE=23 -DINTRO_LOGO=0 -DARDUINO=1 -DUSE_AVR_INLINE_ASM=1
# ArduGolf uses SFX only and its patches require commands 0..8. Remove unused
# expression, tremolo, slide and loop state from every sound-engine track.
KERNEL_OPTIONS += -DNO_CHAN_EXPRESSION=1 -DNO_PC_TREMOLO=1
KERNEL_OPTIONS += -DNO_PC_SLIDE=1 -DNO_PC_LOOP=1
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DUART=3 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=32
KERNEL_OPTIONS += -DUART3_PA7_FLOW=1 -DAUDIO_OUT_HSYNC_CYCLES=226 -DAUDIO_OUT_VSYNC_CYCLES=226

COMMON = -mmcu=$(MCU)

CFLAGS = $(COMMON)
CFLAGS += -Wall -Wextra -Wno-unused-parameter -gdwarf-2 -std=gnu11
CFLAGS += -DF_CPU=28636360UL -Os -fsigned-char
CFLAGS += -ffunction-sections -fdata-sections -fno-toplevel-reorder
CFLAGS += -ffreestanding -fomit-frame-pointer -mcall-prologues
# ArduGolf deliberately overlays typed structures on the framebuffer and
# scratch arrays. Prevent strict-aliasing optimizations from breaking them.
CFLAGS += -fno-strict-aliasing
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)

ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections
LDFLAGS += -T $(KERNEL_DIR)/uzebox_linkscript.x

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o \
          uzeboxSoundEngineCore.o uzeboxVideoEngine.o spiram.o sdBase.o ArduGolfRaster.o ArduGolfNet.o un_minimal.o un_wire.o $(GAME).o

LINKONLYOBJECTS =
INCLUDES = -I../network -I"$(KERNEL_DIR)" -I"../data" -I".."

all: verify-renderer verify-multicourse verify-network $(COURSE_PACK) verify-course-pack verify-sfx verify-save verify-resume verify-controls verify-physics verify-title $(TARGET) verify-sram $(GAME).hex $(GAME).eep $(GAME).lss $(GAME).uze size

videoMode23.local.s: $(KERNEL_DIR)/videoMode23/videoMode23.s $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../tools/prepare_video_mode23.py
	$(PYTHON) ../tools/prepare_video_mode23.py $(KERNEL_DIR) .

uzeboxVideoEngineCore.local.S: videoMode23.local.s
	@test -f $@ || $(PYTHON) ../tools/prepare_video_mode23.py $(KERNEL_DIR) .

uzeboxVideoEngineCore.o: videoMode23.local.s uzeboxVideoEngineCore.local.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c uzeboxVideoEngineCore.local.S -o $@

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $<

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $<

ArduGolfRaster.o: ../data/ArduGolfRaster.S ../data/ArduGolfRaster.h
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

sdBase.local.S: $(KERNEL_DIR)/sdBase.S ../tools/prepare_sd_base.py
	$(PYTHON) ../tools/prepare_sd_base.py $< $@

sdBase.o: sdBase.local.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

$(COURSE_PACK): ../tools/build_course_pack.c $(COURSE_SOURCE) ../tools/build_catalog.py ../tools/verify_course_pack.py ../tools/courses.json $(wildcard ../tools/upstream/*.bin)
	$(HOSTCC) -std=gnu11 -Wall -Wextra -Werror -Os -I../tools \
		../tools/build_course_pack.c -o $(COURSE_BUILDER)
	$(COURSE_BUILDER) ArduGolfClassic.dat
	$(PYTHON) ../tools/build_catalog.py --classic ArduGolfClassic.dat --output $(COURSE_PACK)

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

$(GAME).o: ../ArduGolf.c ../ArduGolf.h ../data/ArduGolf.inc ../data/ArduGolfSounds.inc \
           ../data/ArduGolfSaveFormat.h ../data/ArduGolfResumeFormat.h ../data/ArduGolfControl.h ../data/ArduGolfPhysics.h ../data/ArduGolfTitleMenu.h
	$(CC) $(INCLUDES) $(CFLAGS) -c ../ArduGolf.c -o $@

../network/compat.h: ../tools/build_compat.py ../ArduGolf.c ../ArduGolf.h $(COURSE_PACK) Makefile $(wildcard ../data/*.h ../data/*.inc ../data/*.S ../network/*.c ../network/un_*.h ../network/uzenet_rom_identity.h) ../network/ArduGolfNet.h ../tools/prepare_sd_base.py ../tools/prepare_video_mode23.py $(KERNEL_DIR)/spiram.s $(KERNEL_DIR)/sdBase.S $(KERNEL_DIR)/defines.h $(KERNEL_DIR)/uartFast.s $(KERNEL_DIR)/soundMixerInline.s $(KERNEL_DIR)/uzeboxCore.c $(KERNEL_DIR)/uzeboxVideoEngineCore.s $(KERNEL_DIR)/videoMode23/videoMode23.s
	$(PYTHON) ../tools/build_compat.py

ArduGolfNet.o: ../network/ArduGolfNet.c ../network/ArduGolfNet.h ../network/un_minimal.h ../network/un_wire.h ../network/un_cancel.h ../network/uzenet_rom_identity.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
un_minimal.o: ../network/un_minimal.c ../network/un_minimal.h ../network/un_wire.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
un_wire.o: ../network/un_wire.c ../network/un_wire.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@
$(GAME).o: ../network/compat.h

$(OBJECTS): Makefile

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

%.uze: %.hex $(INFO) verify-sram verify-course-pack
	$(UZEBIN_DIR)packrom $(GAME).hex $@ $(INFO)
	$(PYTHON) ../tools/verify_course_pack.py --pack $(COURSE_PACK) --uze $@

UNAME := $(shell sh -c 'uname -s 2>/dev/null || echo not')
AVRSIZEFLAGS := -A $(TARGET)
ifneq (,$(findstring MINGW,$(UNAME)))
AVRSIZEFLAGS := -C --mcu=$(MCU) $(TARGET)
endif

verify-sram: $(TARGET)
	$(PYTHON) ../tools/check_sram.py --elf $(TARGET) --avr-size avr-size \
		--sram $(SRAM_BYTES) --stack-reserve $(STACK_RESERVE)

size: $(TARGET)
	@echo
	@avr-size $(AVRSIZEFLAGS)

.PHONY: all clean verify-renderer verify-multicourse verify-network verify-sram verify-course-pack verify-sfx verify-save verify-resume verify-controls verify-physics verify-title size
clean:
	-rm -rf $(OBJECTS) $(GAME).elf $(GAME).hex $(GAME).eep \
		$(GAME).lss $(GAME).map $(GAME).uze ArduGolfClassic.dat sdBase.local.S videoMode23.local.s uzeboxVideoEngineCore.local.S dep $(COURSE_BUILDER) $(SFX_VERIFIER) \
		$(SAVE_VERIFIER) $(RESUME_VERIFIER) $(CONTROL_VERIFIER) $(PHYSICS_VERIFIER) $(TITLE_VERIFIER) ../tools/verify_network.host

-include $(shell mkdir -p dep 2>/dev/null) $(wildcard dep/*)
