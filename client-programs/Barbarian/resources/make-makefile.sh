#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"

write_if_changed(){
	local out="$1"
	local tmp
	tmp="$(mktemp "${out}.tmp.XXXXXX")"
	cat > "$tmp"
	if [ -f "$out" ] && cmp -s "$tmp" "$out"; then
		rm -f "$tmp"
	else
		mkdir -p "$(dirname "$out")"
		mv "$tmp" "$out"
	fi
}

png_size(){
	file "$1" | awk -F',' '{ print $2 }' | tr -d ' \r\n'
}

xml_2bpp(){
	local img_name="$1" img_w="$2" img_h="$3" img_pal="$4" img_bg="$5" img_var="$6"
	cat <<XML
<?xml version="1.0" ?>
<gfx-xform version="1">
	<input file="../resources/gfx/${img_name}.png" type="png" tile-width="${img_w}" tile-height="${img_h}" />
	<output file="../data/gfx-compressed/${img_name}.inc" type="2bpp" isBackgroundTiles="${img_bg}">
		<palette file="../resources/palette/${img_pal}.png" var-name="graphicsPalette" maxColors="4" exportPalette="false" transparent-color="199"/>
		<tiles var-name="${img_var}"/>
		<maps pointers-size="8">
			<map var-name="${img_var}_skipped_map" top="0" left="0" width="1" height="1" skip-output="true"/>
		</maps>
	</output>
</gfx-xform>
XML
}

xml_4bpp(){
	local img_name="$1" img_w="$2" img_h="$3" img_pal="$4" img_bg="$5" img_var="$6"
	cat <<XML
<?xml version="1.0" ?>
<gfx-xform version="1">
	<input file="../resources/gfx/${img_name}.png" type="png" tile-width="${img_w}" tile-height="${img_h}" />
	<output file="../data/gfx-compressed/${img_name}.inc" type="m478-4" isBackgroundTiles="${img_bg}">
		<palette file="../resources/palette/${img_pal}.png" var-name="graphicsPalette" maxColors="16" exportPal="false"/>
		<tiles var-name="${img_var}"/>
		<maps pointers-size="8">
			<map var-name="${img_var}_skipped_map" top="0" left="0" width="1" height="1" skip-output="true"/>
		</maps>
	</output>
</gfx-xform>
XML
}

TMPDIR="$(mktemp -d)"
trap 'rm -rf "$TMPDIR"' EXIT
mkdir -p ../data/generated-xml ../data/gfx-compressed ../data/music-uncompressed ../default

cat > ../default/m74cfg.h <<'M74CFG'
#ifndef M74CFG_H
#define M74CFG_H

#define M74_SPR_ENABLE     0
#define M74_MSK_ENABLE     0
#define M74_M4_BASE        0

#endif
M74CFG

MAKEFILE="$TMPDIR/Makefile"
GFX_RULES="$TMPDIR/gfx-rules.inc"
SFX_RULES="$TMPDIR/sfx-rules.inc"
MUSIC_RULES="$TMPDIR/music-rules.inc"
SPRITE_DATA="$TMPDIR/sprite-data.inc"
SPRITE_DEFS="$TMPDIR/sprite-defs.inc"
SPRITE_IDS="$TMPDIR/sprite-ids.inc"
BG_DEFS="$TMPDIR/bg-defs.inc"
SD_GFX="$TMPDIR/sd-gen-graphics.cfg"
SD_SND="$TMPDIR/sd-gen-sound.cfg"
MUSIC_CFG="$TMPDIR/music-compression.cfg"
: > "$GFX_RULES"
: > "$SFX_RULES"
: > "$MUSIC_RULES"

cat > "$MAKEFILE" <<'MAKE_TOP'
###############################################################################
# Makefile for the project Barbarian
###############################################################################

## General Flags
PROJECT = Barbarian
GAME = Barbarian
UZE_SHORT = BARBARIA
UZE_FILE = $(UZE_SHORT).uze
MCU = atmega644
TARGET = $(GAME).elf
CC = avr-gcc
INFO=../gameinfo.properties
UZEBIN_DIR = ../../../bin

## Kernel settings
KERNEL_DIR = ../../../kernel

## Escape spaces in mixer path (due to custom sounds.inc)
EMPTY:=
SPACE:= $(EMPTY) $(EMPTY)
SPACE_ESC:= \$(SPACE)
MIX_PATH:= $(realpath ../data/sounds.inc)
MIX_PATH_ESC:= $(subst $(SPACE),$(SPACE_ESC),$(MIX_PATH))

KERNEL_OPTIONS  = -DVIDEO_MODE=748 -DINTRO_LOGO=0 -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0 -DAUDIO_OUT_HSYNC_CYCLES=230
BARB_NET ?= 1
UZENET_DIR ?= /mnt/c/uzenet-master/custom-firmware
ifeq ($(BARB_NET),1)
KERNEL_OPTIONS += -DBARB_NET=1
NET_OBJECTS = un_minimal_avr.o un_uart_avr.o
NET_CORE = net-kernel/uzeboxSoundEngineCore.s
else
NET_CORE = net-kernel/uzeboxSoundEngineCore.s
endif

## Options common to compile, link and assembly rules
COMMON = -mmcu=$(MCU)

## Compile options common for all C compilation units.
CFLAGS = $(COMMON)
CFLAGS += -Wall -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL -Os -fsigned-char -ffunction-sections -fdata-sections -fno-inline-functions-called-once -fno-toplevel-reorder -mcall-prologues -mrelax
CFLAGS += -MD -MP -MT $(*F).o -MF dep/$(@F).d
CFLAGS += $(KERNEL_OPTIONS)
CFLAGS += -DBARB_USE_UZEBOX_SOUND=1 -DBARB_ENABLE_SPRITE_FLASH_DATA=0 -DBARB_M748_TEST_PATTERN=$(BARB_M748_TEST_PATTERN) -DBARB_M748_FULL_DEMO_TEST=$(BARB_M748_FULL_DEMO_TEST) -DBARB_M748_FULL_ROW_TABLE=$(BARB_M748_FULL_ROW_TABLE)
CFLAGS += -DBARB_M748_RENDER_START=$(BARB_M748_RENDER_START) -DBARB_M748_RENDER_LINES=$(BARB_M748_RENDER_LINES) -DBARB_BG_CROP_TOP=$(BARB_BG_CROP_TOP) -DBARB_DEBUG_BG_CYCLE=$(BARB_DEBUG_BG_CYCLE) -DBARB_DEBUG_BG_AUTO_FRAMES=$(BARB_DEBUG_BG_AUTO_FRAMES) -DBARB_DEBUG_FRAME_VSYNC_COUNTER=$(BARB_DEBUG_FRAME_VSYNC_COUNTER) -DBARB_SPI_YIELD_ENABLE=$(BARB_SPI_YIELD_ENABLE) -DBARB_RESTORE_SKIP_REDRAW_SPANS=$(BARB_RESTORE_SKIP_REDRAW_SPANS) -DBARB_DEBUG_WALK_SPRITE=$(BARB_DEBUG_WALK_SPRITE) -DBARB_DEBUG_SKIP_GAMEPLAY=$(BARB_DEBUG_SKIP_GAMEPLAY) -DBARB_DEBUG_FLASH_SPRITE_SOURCE=$(BARB_DEBUG_FLASH_SPRITE_SOURCE) -DBARB_DEBUG_RENDER_INTERVAL=$(BARB_DEBUG_RENDER_INTERVAL) -DBARB_DEBUG_SPI_STATS=$(BARB_DEBUG_SPI_STATS) -DBARB_RENDER_FIRST=$(BARB_RENDER_FIRST) -DBARB_DEBUG_AUDIO_SERVICE=$(BARB_DEBUG_AUDIO_SERVICE) -DBARB_AUDIO_STAGE_SLOT_BYTES=$(BARB_AUDIO_STAGE_SLOT_BYTES) -DBARB_AUDIO_STAGE_CHUNKS_PER_FRAME=$(BARB_AUDIO_STAGE_CHUNKS_PER_FRAME) -DBARB_AUDIO_STAGE_CHUNK_BYTES=$(BARB_AUDIO_STAGE_CHUNK_BYTES) -DBARB_PLAYER_B_COLOR_INDEX=$(BARB_PLAYER_B_COLOR_INDEX)
CFLAGS += -include m74cfg.h

## Assembly specific flags
ASMFLAGS = $(COMMON)
ASMFLAGS += $(CFLAGS)
ASMFLAGS += -x assembler-with-cpp -Wa,-gdwarf2

## Linker flags
LDFLAGS = $(COMMON)
LDFLAGS += -Wl,-Map=$(GAME).map
LDFLAGS += -Wl,-gc-sections
LDFLAGS += -Wl,--relax

USE_LTO ?= 0
# avr-gcc 5.4 often grows this project with LTO; leave it opt-in only.
ifeq ($(USE_LTO),1)
CFLAGS += -flto
LDFLAGS += -flto
endif

## Intel Hex file production flags
HEX_FLASH_FLAGS = -R .eeprom

HEX_EEPROM_FLAGS = -j .eeprom
HEX_EEPROM_FLAGS += --set-section-flags=.eeprom="alloc,load"
HEX_EEPROM_FLAGS += --change-section-lma .eeprom=0 --no-change-warnings

## Objects that must be built in order to link
OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxSoundEngine.o uzeboxSoundEngineCore.o uzeboxVideoEngine.o spiram.o sdBase.o $(GAME).o $(NET_OBJECTS)

## Objects explicitly added by the user
LINKONLYOBJECTS =

## Include Directories
INCLUDES = -I"$(KERNEL_DIR)"
INCLUDES += -Inet-kernel -I$(UZENET_DIR)/client -I$(UZENET_DIR)/include

# Resource generation is dependency-based. It does not rebuild unless source assets,
# generated XML/CFG files, or converter inputs are newer than the outputs.
# Normal builds refresh generated media only when source assets changed. Use
# `make BUILD_MEDIA=0` to skip media dependency checks during code-only iteration.
BUILD_MEDIA ?= 1
BARB_M748_TEST_PATTERN ?= 0
BARB_M748_FULL_DEMO_TEST ?= 0
BARB_M748_FULL_ROW_TABLE ?= 0
BARB_M748_RENDER_START ?= 104
BARB_M748_RENDER_LINES ?= 112
BARB_BG_CROP_TOP ?= 8
BARB_DEBUG_BG_CYCLE ?= 0
BARB_DEBUG_BG_AUTO_FRAMES ?= 0
BARB_DEBUG_FRAME_VSYNC_COUNTER ?= 0
BARB_SPI_YIELD_ENABLE ?= 0
BARB_RESTORE_SKIP_REDRAW_SPANS ?= 1
BARB_DEBUG_WALK_SPRITE ?= 0
BARB_DEBUG_SKIP_GAMEPLAY ?= 0
BARB_DEBUG_FLASH_SPRITE_SOURCE ?= 0
BARB_DEBUG_RENDER_INTERVAL ?= 1
BARB_DEBUG_SPI_STATS ?= 0
BARB_RENDER_FIRST ?= 1
BARB_PLAYER_B_COLOR_INDEX ?= 3
BARB_DEBUG_AUDIO_SERVICE ?= 1
BARB_AUDIO_STAGE_SLOT_BYTES ?= 12288
BARB_AUDIO_STAGE_CHUNKS_PER_FRAME ?= 2
BARB_AUDIO_STAGE_CHUNK_BYTES ?= 64
ifeq ($(strip $(BARB_DEBUG_RENDER_INTERVAL)),)
BARB_DEBUG_RENDER_INTERVAL := 1
endif
ifeq ($(BUILD_MEDIA),1)
MEDIA_PREREQS = $(MEDIA_RESOURCES)
else
MEDIA_PREREQS =
endif

#Resources
MAKE_TOP

printf '0,1,0,0,0,0,../data/BARB-GFX.DAT,\n' > "$SD_GFX"
printf '#FLASH-DIR-FILE=../data/gfx-dir.inc\n' >> "$SD_GFX"
printf '#FLASH-DIR-DO-LENGTH=1\n' >> "$SD_GFX"
printf '#FLASH-DIR-ARRAY=gfx_dir\n' >> "$SD_GFX"

printf 'const void * const sprite_frames[] PROGMEM = {\n' > "$SPRITE_DEFS"
printf '/* Auto-generated logical sprite IDs. No image data. */\n#define SPRITE_DATA_SIZE\t0\n' > "$SPRITE_IDS"
: > "$SPRITE_DATA"
printf 'const u32 bg_offsets[] PROGMEM = {\n' > "$BG_DEFS"

SPRITE_DEF_NUM=0
SPRITE_DATA_SIZE=0
BG_OFFSET=0
BG_DATA_SIZE=0
BG_COUNT=0
SPRITE_NAMES=""
SPRITE_DEFINES=""
SPRITE_WIDTHS=""
SPRITE_HEIGHTS=""

while IFS= read -r FILE; do
	FILE_NAME="$(basename "$FILE")"
	IMG_NAME="${FILE_NAME%.png}"
	if [[ "$IMG_NAME" == 80-* ]]; then
		IMG_NAME="${IMG_NAME:3}"
	fi
	IMG_VAR="${IMG_NAME//-/_}"
	IMG_BG='false'
	if [[ "$IMG_NAME" == *bg* ]]; then
		IMG_BG='true'
		((BG_COUNT+=1))
	fi

	IMG_PAL='player-palette'
	if [[ "$IMG_NAME" == *drax* ]]; then
		IMG_PAL='drax-palette'
	elif [[ "$IMG_NAME" == *forest* ]]; then
		IMG_PAL='forest-palette'
	elif [[ "$IMG_NAME" == *plaine* ]]; then
		IMG_PAL='plaine-palette'
	elif [[ "$IMG_NAME" == *arena* ]]; then
		IMG_PAL='arena-palette'
	elif [[ "$IMG_NAME" == *throne* ]]; then
		IMG_PAL='throne-palette'
	elif [[ "$IMG_NAME" == *title* ]]; then
		IMG_PAL='title-palette'
	fi

	RES="$(png_size "$FILE")"
	IMG_W="${RES%x*}"
	IMG_H="${RES#*x}"
	IMG_VAR_UPPER="$(printf '%s' "$IMG_VAR" | tr '[:lower:]' '[:upper:]')"
	echo "[$IMG_NAME][$IMG_W][$IMG_H][$IMG_PAL][$IMG_VAR]"

	if [[ "$IMG_NAME" == bg-* ]]; then
		xml_4bpp "$IMG_NAME" "$IMG_W" "$IMG_H" "$IMG_PAL" "$IMG_BG" "$IMG_VAR" | write_if_changed "../data/generated-xml/${IMG_NAME}.xml"
		printf '	%sUL,\n' "$BG_OFFSET" >> "$BG_DEFS"
		BG_SIZE=$(( (IMG_W / 2) * IMG_H ))
		BG_OFFSET=$(( BG_OFFSET + BG_SIZE ))
		BG_DATA_SIZE=$(( BG_DATA_SIZE + BG_SIZE ))
	else
		xml_2bpp "$IMG_NAME" "$IMG_W" "$IMG_H" "$IMG_PAL" "$IMG_BG" "$IMG_VAR" | write_if_changed "../data/generated-xml/${IMG_NAME}.xml"
		printf '#include "gfx-compressed/%s.inc"\n' "$IMG_NAME" >> "$SPRITE_DATA"
		SPRITE_NAMES="${SPRITE_NAMES}
${IMG_VAR},"
		SPRITE_DEFINES="${SPRITE_DEFINES}
#define SPR_${IMG_VAR_UPPER}		${SPRITE_DEF_NUM}"
		printf '#define SPR_%s\t\t%s\n' "$IMG_VAR_UPPER" "$SPRITE_DEF_NUM" >> "$SPRITE_IDS"
		((SPRITE_DEF_NUM+=1))
		SPRITE_WIDTHS="${SPRITE_WIDTHS}
${IMG_W},	//${IMG_VAR}"
		SPRITE_HEIGHTS="${SPRITE_HEIGHTS}
${IMG_H},	//${IMG_VAR}"
		SPRITE_SIZE=$(( (IMG_W / 4) * IMG_H ))
		SPRITE_DATA_SIZE=$(( SPRITE_DATA_SIZE + SPRITE_SIZE ))
	fi

	printf 'GFX_RESOURCES += ../data/gfx-compressed/%s.inc\n' "$IMG_NAME" >> "$MAKEFILE"
	printf '../data/gfx-compressed/%s.inc,0,0,0,NULL,\n' "$IMG_NAME" >> "$SD_GFX"
	cat >> "$GFX_RULES" <<GFX_RULE
../data/gfx-compressed/${IMG_NAME}.inc: ../resources/gfx/${IMG_NAME}.png ../resources/palette/${IMG_PAL}.png ../data/generated-xml/${IMG_NAME}.xml
	\$(UZEBIN_DIR)/gconvert ../data/generated-xml/${IMG_NAME}.xml

GFX_RULE
	done < <(find gfx -maxdepth 1 -type f -name '*.png' | sort)

cat >> "$MAKEFILE" <<'MAKE_GFX_PACK'
GFX_PACKED_RESOURCES += ../data/BARB-GFX.DAT
GFX_PACKED_RESOURCES += ../data/bg-defs.inc
SPR_PACKED_RESOURCES += ../data/BARB-SPR.DAT
SPR_PACKED_RESOURCES += ../data/sprite-spanfmt.inc
SPR_PACKED_RESOURCES += ../data/debug-sprite-spanfmt.inc

MAKE_GFX_PACK

printf '%s\n' "$SPRITE_NAMES" >> "$SPRITE_DEFS"
printf '};\n\n' >> "$SPRITE_DEFS"
printf '#define SPRITE_DATA_SIZE\t%s\n\n' "$SPRITE_DATA_SIZE" >> "$SPRITE_DEFS"
printf '%s\n\n' "$SPRITE_DEFINES" >> "$SPRITE_DEFS"
printf 'const unsigned char sprite_widths[] PROGMEM = {\n%s\n};\n\n' "$SPRITE_WIDTHS" >> "$SPRITE_DEFS"
printf 'const unsigned char sprite_heights[] PROGMEM = {\n%s\n};\n' "$SPRITE_HEIGHTS" >> "$SPRITE_DEFS"
printf '\nconst unsigned char sprite_widths[] PROGMEM = {\n%s\n};\n\n' "$SPRITE_WIDTHS" >> "$SPRITE_IDS"
printf 'const unsigned char sprite_heights[] PROGMEM = {\n%s\n};\n' "$SPRITE_HEIGHTS" >> "$SPRITE_IDS"

printf '};\n\n' >> "$BG_DEFS"
printf '#define BG_ARENA\t\t0u\n' >> "$BG_DEFS"
printf '#define BG_FOREST\t\t1u\n' >> "$BG_DEFS"
printf '#define BG_MENU\t\t2u\n' >> "$BG_DEFS"
printf '#define BG_PLAINE\t\t3u\n' >> "$BG_DEFS"
printf '#define BG_THRONE\t\t4u\n' >> "$BG_DEFS"
printf '#define BG_TITLE\t\t5u\n' >> "$BG_DEFS"
printf '#define BG_COUNT\t\t%su\n' "$BG_COUNT" >> "$BG_DEFS"
printf '#define BG_DATA_SIZE\t%sUL\n' "$BG_DATA_SIZE" >> "$BG_DEFS"

cat >> "$GFX_RULES" <<'GFX_PACK_RULE'
../data/BARB-GFX.DAT ../data/bg-defs.inc: ../resources/make-bg-dat.py ../resources/gfx/bg-arena.png ../resources/gfx/bg-forest.png ../resources/gfx/bg-menu.png ../resources/gfx/bg-plaine.png ../resources/gfx/bg-throne.png ../resources/gfx/bg-title.png ../resources/palette/arena-palette.png ../resources/palette/forest-palette.png ../resources/palette/plaine-palette.png ../resources/palette/throne-palette.png ../resources/palette/title-palette.png
	python3 ../resources/make-bg-dat.py

GFX_PACK_RULE

{
	printf '../data/BARB-SPR.DAT ../data/sprite-spanfmt.inc ../data/debug-sprite-spanfmt.inc ../data/debug-sprite-spanfmt-data.inc: ../resources/make-debug-sprites.py'
	while IFS= read -r FILE; do
		case "$(basename "$FILE")" in
			bg-*) continue ;;
		esac
		printf ' ../resources/gfx/%s' "$(basename "$FILE")"
	done < <(find gfx -maxdepth 1 -type f -name '*.png' | sort)
	printf '\n\tpython3 ../resources/make-debug-sprites.py\n\n'
} >> "$GFX_RULES"

printf '1,1,-1,0,0,0,../data/BARB-SND.DAT,\n' > "$SD_SND"
printf '#FLASH-DIR-FILE=../data/sfx-dir.inc\n' >> "$SD_SND"
printf '#FLASH-DIR-DO-LENGTH=1\n' >> "$SD_SND"
printf '#FLASH-DIR-ARRAY=sfx_dir\n' >> "$SD_SND"

while IFS= read -r FILE; do
	FILE_NAME="$(basename "$FILE")"
	SFX_NAME="${FILE_NAME%.*}"
	echo "[$SFX_NAME]"
	printf 'SFX_UNCOMPRESSED_LIST += ../resources/sfx/%s\n' "$FILE_NAME" >> "$MAKEFILE"
	printf '../resources/sfx/%s,0,0,6,NULL\n' "$FILE_NAME" >> "$SD_SND"
done < <(find sfx -maxdepth 1 -type f | sort)

cat >> "$MAKEFILE" <<'MAKE_SFX_PACK'
SFX_PACKED_RESOURCES += ../data/BARB-SND.DAT

MAKE_SFX_PACK

printf '0,0,0,0,../data/music-compressed.inc,\n' > "$MUSIC_CFG"
printf '#NEXT\n' >> "$SD_SND"
printf '0,1,-1,-1,0,0,../data/BARB-SND.DAT\n' >> "$SD_SND"
printf '#FLASH-DIR-FILE=../data/music-dir.inc\n' >> "$SD_SND"
printf '#FLASH-DIR-DO-LENGTH=1\n' >> "$SD_SND"
printf '#FLASH-DIR-ARRAY=mus_dir\n' >> "$SD_SND"

NUM_TRACKS=0
while IFS= read -r FILE; do
	FILE_NAME="$(basename "$FILE")"
	MUS_NAME="${FILE_NAME%.mid}"
	echo "[$MUS_NAME]"
	printf 'MUSIC_UNCOMPRESSED_RESOURCES += ../data/music-uncompressed/%s.inc\n' "$MUS_NAME" >> "$MAKEFILE"
	cat >> "$MUSIC_RULES" <<MUSIC_RULE
../data/music-uncompressed/${MUS_NAME}.inc: ../resources/midi/${MUS_NAME}.mid
	\$(UZEBIN_DIR)/midiconv -f 60 ../resources/midi/${MUS_NAME}.mid ../data/music-uncompressed/${MUS_NAME}.inc -v${MUS_NAME}

MUSIC_RULE
	printf '../data/music-uncompressed/%s.inc,255,%s,\n' "$MUS_NAME" "$MUS_NAME" >> "$MUSIC_CFG"
	printf '../data/music-compressed.inc,%s,0,0,NULL\n' "$NUM_TRACKS" >> "$SD_SND"
	((NUM_TRACKS+=1))
done < <(find midi -maxdepth 1 -type f -name '*.mid' | sort)

cat >> "$MAKEFILE" <<'MAKE_MUSIC_PACK'
MUSIC_RESOURCES += $(MUSIC_UNCOMPRESSED_RESOURCES)
MUSIC_RESOURCES += ../data/music-compressed.inc

MEDIA_RESOURCES = $(GFX_RESOURCES) $(GFX_PACKED_RESOURCES) $(SPR_PACKED_RESOURCES) $(MUSIC_RESOURCES) $(SFX_PACKED_RESOURCES) BARBDATA.DAT
GENERATED_MEDIA = $(MEDIA_RESOURCES)

## Build
all: $(MEDIA_PREREQS) $(TARGET) $(GAME).hex $(GAME).eep $(GAME).lss $(UZE_FILE) size

.PHONY: media
media: $(MEDIA_RESOURCES)

## Rebuild resources
MAKE_MUSIC_PACK

cat "$GFX_RULES" >> "$MAKEFILE"
cat "$SFX_RULES" >> "$MAKEFILE"
cat >> "$MUSIC_RULES" <<'MUSIC_PACK_RULE'
../data/music-compressed.inc: ../data/music-compression.cfg $(MUSIC_UNCOMPRESSED_RESOURCES)
	$(UZEBIN_DIR)/mconvert ../data/music-compression.cfg

../data/BARB-SND.DAT: ../data/sd-gen-sound.cfg $(SFX_UNCOMPRESSED_LIST) ../data/music-compressed.inc
	$(UZEBIN_DIR)/dconvert ../data/sd-gen-sound.cfg

MUSIC_PACK_RULE
cat "$MUSIC_RULES" >> "$MAKEFILE"

cat >> "$MAKEFILE" <<'MAKE_BOTTOM'
## Compile Kernel files
uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

uzeboxSoundEngineCore.o: $(NET_CORE)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

.PHONY: force-network
net-kernel/network_compat.h: force-network
	python3 ../tools/prepare_network.py

$(OBJECTS): net-kernel/network_compat.h
net-kernel/uzeboxSoundEngineCore.s: net-kernel/network_compat.h
	@test -f $@

un_minimal_avr.o: $(UZENET_DIR)/client/un_minimal_avr.S
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@
un_uart_avr.o: $(UZENET_DIR)/client/un_uart_avr.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

.PHONY: force-profile
.build-profile: force-profile
	@echo '$(BARB_NET)' | cmp -s - $@ || echo '$(BARB_NET)' > $@
$(OBJECTS): .build-profile

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxSoundEngine.o: $(KERNEL_DIR)/uzeboxSoundEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

sdBase.o: $(KERNEL_DIR)/sdBase.S $(DIRS)
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

## Compile game sources
#asmFunctions.o: ../asmFunctions.s
#	$(CC) $(INCLUDES) $(ASMFLAGS) -c  $<

$(GAME).o: ../$(GAME).c $(MEDIA_PREREQS)
	$(CC) $(INCLUDES) $(CFLAGS) -c  $<

##Link
$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) $(LINKONLYOBJECTS) $(LIBDIRS) $(LIBS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS)  $< $@

%.eep: $(TARGET)
	-avr-objcopy $(HEX_EEPROM_FLAGS) -O ihex $< $@ || exit 0

%.lss: $(TARGET)
	avr-objdump -h -S $< > $@

BARBDATA.DAT: ../data/BARB-GFX.DAT ../data/BARB-SPR.DAT ../data/BARB-SND.DAT
	cat ../data/BARB-GFX.DAT ../data/BARB-SPR.DAT ../data/BARB-SND.DAT > $@

.DELETE_ON_ERROR:
$(UZE_FILE): $(GAME).hex $(TARGET) BARBDATA.DAT ../tools/check_rom_budget.py
	python3 ../tools/build_timelines.py --check
	python3 ../tools/check_rom_budget.py $(TARGET)
	$(UZEBIN_DIR)/packrom $(GAME).hex $@ $(INFO)
	cp $@ $(GAME).uze

.PHONY: check-logic timelines
.PHONY: check-network
check-network: $(TARGET)
	python3 ../tests/check_network.py
	python3 ../tests/check_uart_timing.py

timelines:
	python3 ../tools/build_timelines.py

check-logic:
	python3 ../tools/build_timelines.py --check
	python3 ../tests/check_movement.py
	python3 ../tests/check_movement.py --jump
	python3 ../tests/check_movement.py --crouch
	python3 ../tests/check_logic.py
	python3 ../tests/check_round_reset.py
	$(HOSTCC) -std=c99 -Wall -Wextra -Werror ../tests/check_clock.c -o /tmp/barbarian-check-clock
	/tmp/barbarian-check-clock

HOSTCC ?= gcc

UNAME := $(shell sh -c 'uname -s 2>/dev/null || echo not')
AVRSIZEFLAGS := -A ${TARGET}
ifneq (,$(findstring MINGW,$(UNAME)))
AVRSIZEFLAGS := -C --mcu=${MCU} ${TARGET}
endif

size: ${TARGET}
	@echo
	@avr-size -C --mcu=${MCU} ${TARGET}

## Clean target
.PHONY: clean clean-media
clean:
	-rm -rf $(OBJECTS) $(GAME).* dep/* *.uze BARBDATA.DAT

clean-media:
	-rm -rf $(GENERATED_MEDIA)

## Other dependencies
-include $(shell mkdir dep 2>/dev/null) $(wildcard dep/*)
MAKE_BOTTOM

write_if_changed ../data/sprite-data.inc < "$SPRITE_DATA"
write_if_changed ../data/sprite-defs.inc < "$SPRITE_DEFS"
write_if_changed ../data/sprite-ids.inc < "$SPRITE_IDS"
write_if_changed ../data/bg-defs.inc < "$BG_DEFS"
write_if_changed ../data/sd-gen-graphics.cfg < "$SD_GFX"
write_if_changed ../data/sd-gen-sound.cfg < "$SD_SND"
write_if_changed ../data/music-compression.cfg < "$MUSIC_CFG"
write_if_changed legacy-mode748.mk < "$MAKEFILE"
write_if_changed ../default/Makefile <<'MAKE_DEFAULT'
include ../platform/build.mk
MAKE_DEFAULT
rm -f ../default/makefile
