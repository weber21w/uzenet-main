# Native Mode 13 build for the Joust 7800 gameplay port.
#
# Source files intentionally live in the project root/src/uzebox directories;
# default/ only contains this Makefile, matching normal Uzebox demo layout.
# The default target links the kernel and enforces ATmega644 memory limits.
# NATIVE=0 retains the older analysis scaffold for development.

NATIVE ?= 1
PYTHON ?= python3
RAM_TILES_COUNT ?= auto
STACK_RESERVE ?= auto
WITH_UZENET ?= 1
SAMPLE_AUDIO ?= 1
AUDIO_PACK ?= audio-complete/JOUST.SFX
UZENET_FIRMWARE ?= ../firmware-client
SCREEN_LINES ?= 184
MAX_SPRITES ?= 38
NETWORK_BUILD ?= 172

PROJECT := JOUST78
MCU ?= atmega644
F_CPU ?= 28636360UL
VIDEO_MODE ?= 3
KERNEL_DIR ?= ../kernel
AVR_CC ?= avr-gcc
AVR_OBJCOPY ?= avr-objcopy
AVR_SIZE ?= avr-size
PACKROM ?= ../../../bin/packrom
INFO ?= ../gameinfo.properties
UZEBOX_USE_MODE24_RLE ?= 0

ROOT := ..
CFLAGS ?= -mmcu=$(MCU) -Wall -Wextra -Os -std=gnu99 -fsigned-char -ffunction-sections -fdata-sections
CFLAGS += -DF_CPU=$(F_CPU) -DVIDEO_MODE=$(VIDEO_MODE) -DINTRO_LOGO=0 -DJOUST_USE_7800_HSC=0 -DJOUST_UZEBOX_USE_MODE24_RLE=$(UZEBOX_USE_MODE24_RLE)
CFLAGS += -I$(ROOT) -I$(ROOT)/include -I$(ROOT)/uzebox -I$(ROOT)/generated -I$(KERNEL_DIR)
LDFLAGS ?= -mmcu=$(MCU) -Wl,-gc-sections -Wl,--relax

CORE_SRC := \
	$(ROOT)/joust_main.c \
	$(ROOT)/joust_uzebox_input.c \
	$(ROOT)/joust_uzebox_runtime.c \
	$(ROOT)/src/ram.c \
	$(ROOT)/src/tables.c \
	$(ROOT)/src/platform_stub.c \
	$(ROOT)/src/game.c \
	$(ROOT)/src/egg.c \
	$(ROOT)/src/physics.c \
	$(ROOT)/src/collision_score.c \
	$(ROOT)/src/platform_collision.c \
	$(ROOT)/src/enemy_ai.c \
	$(ROOT)/src/wave.c \
	$(ROOT)/src/pterry.c \
	$(ROOT)/src/troll.c \
	$(ROOT)/src/hud_messages.c \
	$(ROOT)/src/render.c \
	$(ROOT)/src/frontend.c \
	$(ROOT)/src/hsc.c \
	$(ROOT)/src/view_tilesprites.c \
	$(ROOT)/uzebox/joust_uzebox_backend.c \
	$(ROOT)/uzebox/joust_uzebox_assets.c

ifeq ($(UZEBOX_USE_MODE24_RLE),1)
CORE_SRC += \
	$(ROOT)/joust_video_mode24_rle.c \
	$(ROOT)/videoMode24_stub.c
else
CORE_SRC += \
	$(ROOT)/joust_video_mode3like.c
endif

OBJ := $(notdir $(CORE_SRC:.c=.o))

vpath %.c $(ROOT) $(ROOT)/src $(ROOT)/uzebox

ifeq ($(NATIVE),1)
all: native
else
all: $(PROJECT).hex
endif

native:
	$(PYTHON) $(ROOT)/tools/build_native.py --kernel $(KERNEL_DIR) --ram-tiles $(RAM_TILES_COUNT) --stack-reserve $(STACK_RESERVE) --screen-lines $(SCREEN_LINES) --max-sprites $(MAX_SPRITES) --with-uzenet $(WITH_UZENET) --sample-audio $(SAMPLE_AUDIO) --audio-pack $(AUDIO_PACK) --uzenet-firmware $(UZENET_FIRMWARE) --network-build $(NETWORK_BUILD)
	cp native/$(PROJECT).elf $(PROJECT).elf
	cp native/$(PROJECT).hex $(PROJECT).hex
	$(AVR_SIZE) -C --mcu=$(MCU) $(PROJECT).elf
	$(PYTHON) $(ROOT)/tools/prepare_dependency.py $(AUDIO_PACK) native/JOUST-DATA.bin --info $(INFO) --properties-out native/gameinfo.properties
	@$(PACKROM) $(PROJECT).hex $(PROJECT).UZE native/gameinfo.properties > native/packrom.log 2>&1 || { cat native/packrom.log; exit 1; }
	@echo "Packed $(PROJECT).UZE"

uze: native

$(PROJECT).elf: $(OBJ)
	$(AVR_CC) $(LDFLAGS) $^ -o $@
	$(AVR_SIZE) $@

$(PROJECT).hex: $(PROJECT).elf
	$(AVR_OBJCOPY) -O ihex -R .eeprom $< $@

%.o: %.c
	$(AVR_CC) $(CFLAGS) -MMD -MP -c $< -o $@

clean:
	rm -f *.o *.d *.elf *.hex *.map *.uze *.UZE
	rm -f native/*.o native/*.su native/*.elf native/*.hex native/*.map native/*.ld native/*.txt
	rm -f native/packrom.log
	rm -f native/kernel/joust_native_asset_banks.h native/kernel/uzeboxVideoEngine.c native/kernel/videoMode13/videoMode13.c

# Native builds use build_native.py, not these legacy dependency files.
# Never parse dependencies while cleaning: Windows drive-letter paths in old
# .d files are invalid to Linux make and would prevent cleanup in WSL.
ifeq ($(NATIVE),0)
ifeq ($(filter clean,$(MAKECMDGOALS)),)
-include $(OBJ:.o=.d)
endif
endif

.PHONY: all clean native uze

