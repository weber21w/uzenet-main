.DEFAULT_GOAL := all
###############################################################################
# UzenetOS (UNOS) — 288x216 4+4 Split-Palette ESP8266 Coprocessor Desktop OS
###############################################################################
PROJECT = UNOS
MCU = atmega644
TARGET = $(PROJECT).elf
CC = avr-gcc

# Sibling Uzebox SDK supplies packrom; the UNOS kernel is bundled below.
UZEBOX_ROOT ?= ../../../../uzebox-master
UZEBIN_DIR ?= $(UZEBOX_ROOT)/bin/
PACKROM ?= $(patsubst %/,%,$(UZEBIN_DIR))/packrom
KERNEL_DIR ?= ../kernel

COMMON = -mmcu=$(MCU)
KERNEL_OPTIONS = -DUOS_REMOTE=0 -DUZEOS_BPP=2 -DUZEOS_COLOR5=1 -DUOS_COPROC=1
KERNEL_OPTIONS += -DUOS_VIDEO_TEST=0 -DUOS_GUI=0
KERNEL_OPTIONS += -DVIDEO_MODE=0 -DINTRO_LOGO=0 -DCENTER_ADJUSTMENT=0
KERNEL_OPTIONS += -DSOUND_MIXER=MIXER_TYPE_VSYNC -DCUSTOM_SOUND_MIXER=1
KERNEL_OPTIONS += -DNO_CHANNELS=1 -DENABLE_MIXER=0 -DINCLUDE_DEFAULT_WAVES=0
KERNEL_OPTIONS += -DAUDIO_OUT_HSYNC_CYCLES=167 -DAUDIO_OUT_VSYNC_CYCLES=62
KERNEL_OPTIONS += -DUART=0 -DRAM_TILES_COUNT=0 -DMAX_SPRITES=0
KERNEL_OPTIONS += -DNO_EEPROM=1 -DNO_EXT_JOYPAD=1 -DNO_SOFT_RESET=1 -DNO_BOOT_COLOR_ADJUST=1
KERNEL_OPTIONS += -DCONTROLLERS_VSYNC_READ=0 -DUZEOS_SPI_ARBITER=1 -DSPIRAM_RELAX_GUARD=1

INCLUDES = -I"$(KERNEL_DIR)" -I".." -I"../scanlineMixer" -I"../input"

CFLAGS = $(COMMON) -Wall -Wextra -gdwarf-2 -std=gnu99 -DF_CPU=28636360UL
CFLAGS += -Os -fsigned-char -ffunction-sections -fdata-sections -flto -fno-inline-small-functions -fmerge-all-constants -MD -MP
CFLAGS += $(KERNEL_OPTIONS) -mcall-prologues

ASMFLAGS = $(CFLAGS) -x assembler-with-cpp -Wa,-gdwarf2
LDFLAGS = $(COMMON) -Os -flto -flto-partition=none -fno-inline-small-functions -mcall-prologues -Wl,-Map=$(PROJECT).map -Wl,-gc-sections -Wl,--relax
HEX_FLASH_FLAGS = -R .eeprom

OBJECTS = uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o \
	bootlib_min.o spiram.o soundMixerUOSBuffered.o audio_buffered.o \
	uos_spi.o uos_input.o uos_ps2.o cursor.o main.o

all: $(TARGET) $(PROJECT).hex $(PROJECT).UZE size

../videoModeUzeOS/color5_scanline.inc: ../tools/gen_color5_scanline.py
	python3 ../tools/gen_color5_scanline.py

uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s ../videoModeUzeOS/videoModeUzeOS.s ../videoModeUzeOS/color5_scanline.inc
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $(KERNEL_DIR)/uzeboxVideoEngineCore.s -o $@

uzeboxCore.o: $(KERNEL_DIR)/uzeboxCore.c
	$(CC) $(INCLUDES) $(CFLAGS) -fno-lto -c $< -o $@

uzeboxVideoEngine.o: $(KERNEL_DIR)/uzeboxVideoEngine.c ../videoModeUzeOS/videoModeUzeOS.c
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

bootlib_min.o: $(KERNEL_DIR)/bootlib_min.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

spiram.o: $(KERNEL_DIR)/spiram.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

soundMixerUOSBuffered.o: ../scanlineMixer/soundMixerUOSBuffered.s
	$(CC) $(INCLUDES) $(ASMFLAGS) -c $< -o $@

audio_buffered.o: ../audio_buffered.c ../uos_audio.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_spi.o: ../uos_spi.c ../uos_spi.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_gfx.o: ../gfx/uos_gfx.c ../gfx/uos_gfx.h ../gfx/font5x7.inc
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_input.o: ../input/uos_input.c ../input/uos_input.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

uos_ps2.o: ../input/uos_ps2.c ../input/uos_ps2.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

radio_adpcm.o: ../audio/radio_adpcm.c ../audio/radio_adpcm.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

cursor.o: ../cursor.c ../cursor.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

main.o: ../main.c ../coproc_apps.inc ../unos_storage.inc ../unos_uapp.inc ../unos_fs.inc ../unos_net.inc ../unos_term80.inc ../uos_spi.h ../uos_audio.h ../gfx/uos_gfx.h ../input/uos_input.h ../input/uos_ps2.h ../cursor.h
	$(CC) $(INCLUDES) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -o $(TARGET)

%.hex: $(TARGET)
	avr-objcopy -O ihex $(HEX_FLASH_FLAGS) $< $@

EMBED_APPS = GAMES=../apps/GAMES.UAP STORE=../apps/STORE.UAP LIVE=../apps/LIVE.UAP SAVES=../apps/SAVES.UAP SETTINGS=../apps/SETTINGS.UAP SOKOBAN=../apps/SOKOBAN.UAP TELNET=../apps/TELNET.UAP XMODEM=../apps/XMODEM.UAP YMODEM=../apps/YMODEM.UAP UZESPY=../apps/TUI80.UAP LICHESS=../apps/LICHESS.UAP PORTAL=../apps/PORTAL.UAP IDE80=../apps/IDE80.UAP MAC128=../apps/MAC128.UAP WBOARD=../apps/WBOARD.UAP HOLDEM=../apps/HOLDEM.UAP BGAMMON=../apps/BGAMMON.UAP CCHECK=../apps/CCHECK.UAP EDIT=../apps/EDIT.UAP PAINT=../apps/PAINT.UAP SHEET=../apps/SHEET.UAP MINES=../apps/MINES.UAP CALC=../apps/CALC.UAP SNAKE=../apps/SNAKE.UAP SOLITAIR=../apps/SOLITAIR.UAP SAVER=../apps/SAVER.UAP IMG=../apps/IMG.UAP MON=../apps/MON.UAP CHAT=../apps/CHAT.UAP IRC=../apps/IRC.UAP WEB=../apps/WEB.UAP HEXVIEW=../apps/HEXVIEW.UAP BSHIP=../apps/BSHIP.UAP FNLOBBY=../apps/FNLOBBY.UAP FUJITZEE=../apps/FUJITZEE.UAP 5CARD=../apps/5CARD.UAP FUJIRKLE=../apps/FUJIRKLE.UAP BARRAGE=../apps/BARRAGE.UAP LAUNCH=../apps/LAUNCH.UAP CLOCK=../apps/CLOCK.UAP JUKEBOX=../apps/JUKEBOX.UAP WEATHER=../apps/WEATHER.UAP TELETEXT=../apps/TELETEXT.UAP UZEMAIL=../apps/UZEMAIL.UAP ZFICTION=../apps/ZFICTION.UAP BBS=../apps/BBS.UAP NETDIAG=../apps/NETDIAG.UAP PHONE=../apps/PHONE.UAP WEBSDR=../apps/WEBSDR.UAP FREEDOS=../apps/FREEDOS.UAP TICKER=../apps/TICKER.UAP UZEIDE=../apps/UZEIDE.UAP BOOKS=../apps/BOOKS.UAP PODCAST=../apps/PODCAST.UAP PYTHON=../apps/PYTHON.UAP AGENT=../apps/AGENT.UAP VNC=../apps/VNC.UAP SOUND=../apps/SOUND.UAP ARCADE=../apps/ARCADE.UAP PUZZLE=../apps/PUZZLE.UAP WEPACK=../apps/WEPACK.UAP MUSIC=../apps/MUSIC.UAP RETROVM=../apps/RETROVM.UAP YOUTUBE=../apps/YOUTUBE.UAP HOME=../apps/HOME.UAP FILES=../apps/FILES.UAP DISKUTIL=../apps/DISKUTIL.UAP ZIP=../apps/ZIP.UAP NETMENU=../apps/NETMENU.UAP SPRITE=../apps/SPRITE.UAP TRACKER=../apps/TRACKER.UAP DOCS=../apps/DOCS.UAP NOTES=../apps/NOTES.UAP FIND=../apps/FIND.UAP PRINT=../apps/PRINT.UAP PROFILE=../apps/PROFILE.UAP APPMGR=../apps/APPMGR.UAP

$(PROJECT).UZE: $(PROJECT).hex ../gameinfo.properties ../tools/pack_unos_pak.py ../apps/GAMES.UAP ../apps/STORE.UAP ../apps/LIVE.UAP ../apps/SAVES.UAP ../apps/SETTINGS.UAP ../apps/SOKOBAN.UAP ../apps/TELNET.UAP ../apps/XMODEM.UAP ../apps/YMODEM.UAP ../apps/TUI80.UAP ../apps/LICHESS.UAP ../apps/PORTAL.UAP ../apps/IDE80.UAP ../apps/MAC128.UAP ../apps/WBOARD.UAP ../apps/HOLDEM.UAP ../apps/BGAMMON.UAP ../apps/CCHECK.UAP ../apps/EDIT.UAP ../apps/PAINT.UAP ../apps/SHEET.UAP ../apps/MINES.UAP ../apps/CALC.UAP ../apps/SNAKE.UAP ../apps/SOLITAIR.UAP ../apps/SAVER.UAP ../apps/IMG.UAP ../apps/MON.UAP ../apps/CHAT.UAP ../apps/IRC.UAP ../apps/WEB.UAP ../apps/HEXVIEW.UAP ../apps/BSHIP.UAP ../apps/FNLOBBY.UAP ../apps/FUJITZEE.UAP ../apps/5CARD.UAP ../apps/FUJIRKLE.UAP ../apps/BARRAGE.UAP ../apps/LAUNCH.UAP ../apps/CLOCK.UAP ../apps/JUKEBOX.UAP ../apps/WEATHER.UAP ../apps/TELETEXT.UAP ../apps/UZEMAIL.UAP ../apps/ZFICTION.UAP ../apps/BBS.UAP ../apps/NETDIAG.UAP ../apps/PHONE.UAP ../apps/WEBSDR.UAP ../apps/FREEDOS.UAP ../apps/TICKER.UAP ../apps/UZEIDE.UAP ../apps/BOOKS.UAP ../apps/PODCAST.UAP ../apps/PYTHON.UAP ../apps/AGENT.UAP ../apps/VNC.UAP ../apps/SOUND.UAP ../apps/ARCADE.UAP ../apps/PUZZLE.UAP ../apps/WEPACK.UAP ../apps/MUSIC.UAP ../apps/RETROVM.UAP ../apps/YOUTUBE.UAP ../apps/HOME.UAP ../apps/FILES.UAP ../apps/DISKUTIL.UAP ../apps/ZIP.UAP ../apps/NETMENU.UAP ../apps/SPRITE.UAP ../apps/TRACKER.UAP ../apps/DOCS.UAP ../apps/NOTES.UAP ../apps/FIND.UAP ../apps/PRINT.UAP ../apps/PROFILE.UAP ../apps/APPMGR.UAP
	avr-objcopy -O binary $(HEX_FLASH_FLAGS) $(TARGET) $(PROJECT).bin
	python3 -c 'import pathlib,sys; n=pathlib.Path("$(PROJECT).bin").stat().st_size; pathlib.Path("$(PROJECT).bin").unlink(); print(f"UNOS flash: {n}/61440 B ({61440-n} B free)"); sys.exit(0 if n<=61440 else f"ERROR: UNOS exceeds 60 KiB bootloader limit by {n-61440} B")'
	$(PACKROM) $(PROJECT).hex $@ ../gameinfo.properties
	python3 ../tools/pack_unos_pak.py $@ $(EMBED_APPS)

size: $(TARGET)
	avr-size -C --mcu=$(MCU) $(TARGET)

check: ../videoModeUzeOS/color5_scanline.inc
	python3 ../tools/check_color5_video.py

clean:
	rm -rf $(OBJECTS) $(OBJECTS:.o=.d) $(TARGET) $(PROJECT).hex $(PROJECT).UZE $(PROJECT).uze $(PROJECT)-program.uze $(PROJECT).lss $(PROJECT).map dep

-include $(wildcard *.d)
.PHONY: all size check clean
