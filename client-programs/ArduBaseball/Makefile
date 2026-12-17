.DEFAULT_GOAL := all
KERNEL_DIR ?= ../../kernel
PACKROM ?= ../../tools/packrom/packrom
CC := avr-gcc
CXX := avr-g++
SOCCER_UART_BAUD ?= 57600
OPTIONS = -DSOCCER_UART_BAUD=$(SOCCER_UART_BAUD) -DUN_MINIMAL_STREAM_EXTENSIONS=1 -DF_CPU=28636360UL -DUZEBOX=1 -DVIDEO_MODE=0 -DVIDEO_MODE_PATH=Uzebox/videoMode -DINTRO_LOGO=0 -DSOUND_MIXER=3 -DCUSTOM_MIXER_FILE=\"Uzebox/soundMixerAdpcm.s\" -DNO_CHANNELS=1 -DAUDIO_OUT_HSYNC_CYCLES=172 -DAUDIO_OUT_VSYNC_CYCLES=172 -DSOUND_CHANNEL_5_ENABLE=0 -DMUSIC_VSYNC_PROCESS=0 -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=16 -DNO_EEPROM_FORMAT=1
COMMON = -mmcu=atmega644 -mrelax -Os -g -Wall -ffunction-sections -fdata-sections -fsigned-char -mcall-prologues -I. -I$(KERNEL_DIR) -IUzebox $(OPTIONS) -MMD -MP
GAME_CPP = Soccer/Engine.cpp Soccer/Renderer.cpp Baseball/Baseball.cpp Baseball/CloseUp.cpp Baseball/Support.cpp Uzebox/UzeboxPlatform.cpp Uzebox/Menu.cpp Uzebox/main.cpp Uzebox/Session.cpp Uzebox/Settings.cpp Uzebox/ColourGraphics.cpp
GAME_C = Uzebox/SerialLink.c Uzebox/NetworkWorkspace.c Uzebox/SoccerNet.c Uzebox/Audio.c
KERNEL_C = uzeboxCore uzeboxVideoEngine
KERNEL_S = uzeboxVideoEngineCore
OBJECTS = $(GAME_CPP:%.cpp=build/%.o) $(GAME_C:%.c=build/%.o) $(KERNEL_C:%=build/kernel/%.o) $(KERNEL_S:%=build/kernel/%.o) build/kernel/uzeboxSoundEngineCore.o build/Uzebox/vendor/uzenet/un_minimal_avr.o build/Uzebox/ColourBlit.o
.PHONY: all clean test compat size
all: dist/ArduBaseball.uze size
compat:
# Hash generated art only after both asset generators have completed.
Uzebox/SoccerNetCompat.h: compat Uzebox/Generated/ColourAssets.inc.h Uzebox/Generated/ColourMenuAssets.inc.h Uzebox/Generated/HudFont.inc Uzebox/Generated/AudioAssets.inc.h Uzebox/Generated/AudioDecode.inc Uzebox/Generated/BattingAssets.inc.h
	python3 tools/net_compat.py $(SOCCER_UART_BAUD)
Uzebox/Generated/ColourAssets.inc.h Uzebox/Generated/ColourMenuAssets.inc.h Uzebox/Generated/HudFont.inc &: tools/generate_colour_assets.py tools/ball_frames.py tools/player_art.py Soccer/Generated/Pitch.inc.h Soccer/Generated/MenuAssets.inc.h
	python3 tools/generate_colour_assets.py
Uzebox/Generated/BattingAssets.inc.h: tools/generate_batting_assets.py tools/generate_colour_assets.py
	python3 tools/generate_batting_assets.py
build/kernel/uzeboxVideoEngineCore.o: Uzebox/Generated/HudFont.inc
build/Baseball/CloseUp.o: Uzebox/Generated/BattingAssets.inc.h
build/Soccer/Renderer.o: Uzebox/Generated/ColourAssets.inc.h
build/Uzebox/Menu.o: Uzebox/Generated/ColourMenuAssets.inc.h
build/Uzebox/SoccerNet.o: Uzebox/SoccerNetCompat.h
# Colour compositing must finish inside the blank interval; optimize its loops.
build/Soccer/Renderer.o: Soccer/Renderer.cpp Makefile
	@mkdir -p $(@D)
	$(CXX) $(COMMON) -O3 -mno-call-prologues -fno-tree-slp-vectorize -std=gnu++11 -fno-exceptions -fno-rtti -c $< -o $@
build/Uzebox/ColourGraphics.o: Uzebox/ColourGraphics.cpp Makefile
	@mkdir -p $(@D)
	$(CXX) $(COMMON) -O3 -mno-call-prologues -fno-tree-slp-vectorize -std=gnu++11 -fno-exceptions -fno-rtti -c $< -o $@
build/%.o: %.cpp Makefile
	@mkdir -p $(@D)
	$(CXX) $(COMMON) -std=gnu++11 -fno-exceptions -fno-rtti -c $< -o $@
build/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(COMMON) -std=gnu99 -c $< -o $@
build/%.o: %.S Makefile
	@mkdir -p $(@D)
	$(CC) $(COMMON) -Wa,-mno-link-relax -x assembler-with-cpp -c $< -o $@
build/kernel/%.o: $(KERNEL_DIR)/%.c Makefile
	@mkdir -p $(@D)
	$(CC) $(COMMON) -std=gnu99 -c $< -o $@
build/kernel/uzeboxVideoEngineCore.o: $(KERNEL_DIR)/uzeboxVideoEngineCore.s Makefile
	@mkdir -p $(@D)
	$(CC) $(COMMON) -Wa,-mno-link-relax -x assembler-with-cpp -c $< -o $@
Uzebox/Generated/AudioAssets.inc.h Uzebox/Generated/AudioDecode.inc &: tools/generate_audio.py tools/adpcm_codec.py data/audio/kick.wav data/audio/bounce.wav data/audio/crowd.wav
	python3 tools/generate_audio.py
build/Uzebox/Audio.o: Uzebox/Generated/AudioAssets.inc.h
build/kernel/uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s Uzebox/soundMixerAdpcm.s Uzebox/Generated/AudioDecode.inc Makefile
	@mkdir -p $(@D)
	$(CC) $(COMMON) -Wa,-mno-link-relax -x assembler-with-cpp -c $< -o $@
build/kernel/shadow/uzeboxCore.c: $(KERNEL_DIR)/uzeboxCore.c tools/patch_audio_boot.py Makefile
	@mkdir -p $(@D)
	python3 tools/patch_audio_boot.py $< $@
build/kernel/uzeboxCore.o: build/kernel/shadow/uzeboxCore.c Makefile
	$(CC) $(COMMON) -std=gnu99 -c $< -o $@
build/ArduBaseball.elf: $(OBJECTS)
	$(CXX) -mmcu=atmega644 -Wl,--gc-sections,--relax,--defsym=__TEXT_REGION_LENGTH__=61440,-Map=build/ArduBaseball.map $(OBJECTS) -o $@
build/ArduBaseball.hex: build/ArduBaseball.elf
	avr-objcopy -O ihex -R .eeprom $< $@
build/network-build.dat build/gameinfo.properties &: Uzebox/SoccerNetCompat.h tools/package_rom.py gameinfo.properties
	python3 tools/package_rom.py prepare
dist/ArduBaseball.uze: build/ArduBaseball.hex build/gameinfo.properties build/network-build.dat tools/package_rom.py
	@mkdir -p dist
	$(PACKROM) build/ArduBaseball.hex $@ build/gameinfo.properties
	python3 tools/package_rom.py verify $@
size: build/ArduBaseball.elf
	avr-size -C --mcu=atmega644 $<
test: all
	python3 tests/test_port.py
clean:
	rm -rf build dist/ArduBaseball.uze
-include $(OBJECTS:.o=.d)
