CC = avr-gcc
CXX = c++
MCU = atmega644
KERNEL_DIR ?= kernel
BUILD = build
OPTS = -DCONTROLLERS_VSYNC_READ=0 -DSNES_MOUSE=0 -DVIDEO_MODE=22 -DINTRO_LOGO=0 -DSOUND_MIXER=MIXER_TYPE_INLINE -DUART=2 -DUART_RX_BUFFER_SIZE=64 -DUART_TX_BUFFER_SIZE=32
CFLAGS = -mmcu=$(MCU) -DF_CPU=28636360UL -Os -gdwarf-2 -std=gnu99 -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder -Wall $(OPTS) -I$(KERNEL_DIR) -I.
GAME_OBJ = $(addprefix $(BUILD)/,MiniGolf.o MgNet.o MgControls.o MgKeyboard.o MgText.o MgRaster.o un_minimal.o un_wire.o)
KERNEL_OBJ = $(addprefix $(BUILD)/,uzeboxCore.o uzeboxVideoEngine.o uzeboxSoundEngine.o uzeboxVideoEngineCore.o uzeboxSoundEngineCore.o spiram.o)
all: $(BUILD)/MINIGOLF.UZE
$(GAME_OBJ) $(KERNEL_OBJ): Makefile
$(BUILD):
	mkdir -p $@
network/compat.h: MiniGolf.c MiniGolf.h MgNet.c MgNet.h MgControls.c MgControls.h MgKeyboard.c MgKeyboard.h MgText.c MgText.h MgRaster.c MgRaster.h circle_rows.inc data.inc official-rom.json tools/configure.py Makefile $(wildcard network/un_*.c network/un_*.h) kernel/videoMode22/videoMode22.s
	python3 tools/configure.py
circle_rows.inc: tools/build_circle_rows.py
	python3 tools/build_circle_rows.py
network/build.h: network/compat.h
	@test -f $@ || python3 tools/configure.py
$(BUILD)/MiniGolf.o $(BUILD)/MgNet.o: network/compat.h network/build.h
$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@
$(BUILD)/%.o: network/%.c | $(BUILD)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@
$(BUILD)/%.o: $(KERNEL_DIR)/%.c | $(BUILD)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@
$(BUILD)/%.o: $(KERNEL_DIR)/%.s | $(BUILD)
	$(CC) $(CFLAGS) -x assembler-with-cpp -MMD -MP -c $< -o $@
$(BUILD)/MiniGolf.elf: $(GAME_OBJ) $(KERNEL_OBJ)
	$(CC) -mmcu=$(MCU) -Wl,--gc-sections,-Map=$(BUILD)/MiniGolf.map $^ -lm -o $@
	avr-size -C --mcu=$(MCU) $@
$(BUILD)/MiniGolf.hex: $(BUILD)/MiniGolf.elf
	avr-objcopy -O ihex -R .eeprom $< $@
$(BUILD)/packrom: tools/packrom.cpp | $(BUILD)
	$(CXX) -O2 -DLINUX $< -o $@
$(BUILD)/assets.dat: tools/package.py data.inc official-rom.json | $(BUILD)
	python3 tools/package.py payload
$(BUILD)/gameinfo.properties: gameinfo.properties $(BUILD)/assets.dat
	cat $< > $@
	printf '\ndependency=build/assets.dat\n' >> $@
$(BUILD)/MINIGOLF.UZE: $(BUILD)/MiniGolf.hex $(BUILD)/packrom $(BUILD)/gameinfo.properties
	$(BUILD)/packrom $< $@ $(BUILD)/gameinfo.properties
	python3 tools/package.py verify
test: all
	python3 tests/run_tests.py
clean:
	rm -rf $(BUILD)
.PHONY: all clean test
-include $(wildcard $(BUILD)/*.d)
