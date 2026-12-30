###############################################################################
# Makefile for UzeNetIRC (Mode 80 code tiles + 128K SPI RAM + UzeNet Coproc)
###############################################################################

PROJECT = UzeNetIRC
GAME    = UzeNetIRC
INFO    = ../gameinfo.properties
MCU     = atmega644
TARGET  = $(GAME).elf
CC      = avr-gcc

KERNEL_DIR  = ../../../kernel
PACKROM     = ../../../bin/packrom

KERNEL_OPTIONS  = -DVIDEO_MODE=80
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_INLINE
KERNEL_OPTIONS += -DSCREEN_TILES_H=80 -DSCREEN_TILES_V=28
KERNEL_OPTIONS += -DMIXER_WAVES=\"irc_waves.inc\"
KERNEL_OPTIONS += -DSOUND_CHANNEL_2_ENABLE=0
KERNEL_OPTIONS += -DSOUND_CHANNEL_3_ENABLE=0
KERNEL_OPTIONS += -DSOUND_CHANNEL_4_ENABLE=0
KERNEL_OPTIONS += -DSOUND_CHANNEL_5_ENABLE=0
KERNEL_OPTIONS += -DUART=0

COMMON = -mmcu=$(MCU)

CFLAGS  = $(COMMON)
CFLAGS += -Wall -Wextra -Wno-unused-parameter -gdwarf-2 -std=gnu99
CFLAGS += -DF_CPU=28636360UL -Os -mcall-prologues -fsigned-char
CFLAGS += -ffunction-sections -fdata-sections -fno-toplevel-reorder
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)

ASMFLAGS  = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

LDFLAGS  = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections
LDFLAGS += -Wl,--relax

HEX_FLASH_FLAGS = -R .eeprom
HEX_EEPROM_FLAGS = -j .eeprom --set-section-flags=.eeprom="alloc,load" --change-section-lma .eeprom=0 --no-change-warnings

OBJECTS  = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o spiram.o
OBJECTS += irc_spiram.o irc_input.o irc_net.o irc_proto.o irc_ui.o main.o

INCLUDES = -I"$(KERNEL_DIR)" -I".."

all: dep $(TARGET) $(GAME).hex $(GAME).uze size

dep:
	@mkdir -p dep

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

%.o: ../%.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $@

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

%.uze: $(TARGET) $(GAME).hex $(INFO)
	$(PACKROM) $(GAME).hex $@ $(INFO)

size: $(TARGET)
	@echo
	@avr-size -C --mcu=$(MCU) $(TARGET)
	@echo "Checking Bootloader 5/6 61440-byte flash limit:"
	@python3 -c 'import subprocess, sys; out=subprocess.check_output(["avr-size","-B","$(TARGET)"]).decode().splitlines()[1].split(); flash=int(out[0])+int(out[1]); ram=int(out[1])+int(out[2]); print(f"  Flash: {flash} / 61440 B ({61440-flash} B free) | SRAM: {ram} / 4096 B ({4096-ram} B free)"); sys.exit(1 if flash > 61440 or ram > 3800 else 0)'

.PHONY: clean
clean:
	rm -rf $(OBJECTS) $(TARGET) $(GAME).hex $(GAME).uze $(GAME).map dep

-include $(wildcard dep/*.d)
