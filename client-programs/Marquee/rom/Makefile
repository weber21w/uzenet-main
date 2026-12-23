# Marquee 644 ROM (milestone 3, solo play).
#
#   make            build build/MARQUEE.UZE: this ROM with MARQUEE.DAT appended
#
# MARQUEE.DAT comes from the trimmed VM build (make TRIM=1 in ..), which fits
# the 64 KB coprocessor arena. Copy MARQUEE.UZE to the SD card root.

MCU     = atmega644
F_CPU   = 28636363UL
CC      = avr-gcc
OBJCOPY = avr-objcopy
SIZE    = avr-size
PACKROM ?= $(firstword $(wildcard $(HOME)/dev/uzebox-master/bin/packrom) packrom)

CFLAGS  = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -Wall -Wextra -std=gnu99 -ffunction-sections -fdata-sections
ASFLAGS = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -x assembler-with-cpp
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections

B       = build
SRCS_C  = marquee_rom.c snes_pad.c
SRCS_S  = video_ccc.S bootlib.S
OBJS    = $(SRCS_C:%.c=$(B)/%.o) $(SRCS_S:%.S=$(B)/%.o)
TRIMDIR = ../build-trim

all: $(B)/MARQUEE.UZE

$(B)/%.o: %.c uzenettube_config.h snes_pad.h
	@mkdir -p $(B)
	$(CC) $(CFLAGS) -c $< -o $@

$(B)/%.o: %.S
	@mkdir -p $(B)
	$(CC) $(ASFLAGS) -c $< -o $@

$(B)/marquee.elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@
	$(SIZE) --format=avr --mcu=$(MCU) $@

$(B)/marquee.hex: $(B)/marquee.elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

$(TRIMDIR)/MARQUEE.DAT: FORCE
	$(MAKE) -C .. TRIM=1 all
	python3 ../tools/pack_data.py $(TRIMDIR) $@

$(B)/MARQUEE.UZE: $(B)/marquee.hex $(TRIMDIR)/MARQUEE.DAT gameinfo.properties
	sed 's|^dependency=.*|dependency=$(abspath $(TRIMDIR)/MARQUEE.DAT)|' gameinfo.properties > $(B)/gameinfo.properties
	$(PACKROM) $(B)/marquee.hex $@ $(B)/gameinfo.properties

clean:
	rm -rf $(B)

FORCE:
.PHONY: all clean FORCE
