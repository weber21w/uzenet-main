.DEFAULT_GOAL := all
ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
AVR_CC ?= avr-gcc
HOST_CC ?= cc
BROWSER_TEST ?= 0
BROWSER_DIRECT ?= 0
BROWSER_BAUD ?= 9600
SUFFIX = $(if $(filter 1,$(BROWSER_TEST)),-test,$(if $(filter 1,$(BROWSER_DIRECT)),-direct,))
NAME = UZEBROWS$(SUFFIX)
OUT = $(ROOT)/default
OBJ = $(OUT)/obj-$(BROWSER_TEST)-$(BROWSER_DIRECT)-$(BROWSER_BAUD)
KERNEL = $(ROOT)/sdk/kernel
PACKROM ?= $(OUT)/packrom
ROM_METADATA = $(ROOT)/official-rom.json
ROM_BUILD := $(shell python3 $(ROOT)/tools/uzenet_rom_metadata.py $(ROM_METADATA) --field build)
DEFINES = -DF_CPU=28636360UL -DVIDEO_MODE=748 -DINTRO_LOGO=0
DEFINES += -DSOUND_MIXER=MIXER_TYPE_INLINE -DSOUND_CHANNEL_5_ENABLE=0
DEFINES += -DUART=1 -DUART_RX_BUFFER_SIZE=128 -DUART_TX_BUFFER_SIZE=128
DEFINES += -DNO_EEPROM_FORMAT=1 -DBROWSER_TEST=$(BROWSER_TEST)
DEFINES += -DBROWSER_DIRECT=$(BROWSER_DIRECT) -DBROWSER_BAUD=$(BROWSER_BAUD)UL
DEFINES += -DUZENET_BROWSER_BUILD=$(ROM_BUILD)UL
DEFINES += -DCONTROLLERS_VSYNC_READ=0
CFLAGS = -mmcu=atmega644 -std=gnu99 -Os -g -Wall -Wextra
CFLAGS += -fsigned-char -ffunction-sections -fdata-sections -fno-toplevel-reorder -MMD -MP
CFLAGS += -I$(KERNEL) -I$(ROOT)/firmware -include $(ROOT)/firmware/m74cfg.h $(DEFINES)
KERNEL_C = uzeboxCore uzeboxSoundEngine uzeboxVideoEngine
KERNEL_ASM = uzeboxVideoEngineCore uzeboxSoundEngineCore spiram bootlib
APP_C = display protocol link assets status input player_keyboard main
OBJECTS = $(addprefix $(OBJ)/,$(addsuffix .o,$(KERNEL_C) $(KERNEL_ASM) $(APP_C)))
$(OBJECTS): $(ROOT)/Makefile $(ROOT)/firmware/m74cfg.h
$(OBJ)/main.o: $(ROM_METADATA) $(ROOT)/tools/uzenet_rom_metadata.py $(ROOT)/firmware/release.h
LDFLAGS = -mmcu=atmega644 -Wl,--gc-sections,-Map=$(OUT)/$(NAME).map
LDFLAGS += -Wl,-T,$(KERNEL)/browser_memory.x -Wl,--defsym=__stack=0x0eff
all: $(OUT)/$(NAME).uze size
$(OBJ):
	mkdir -p $@
$(OBJ)/%.o: $(KERNEL)/%.c | $(OBJ)
	$(AVR_CC) $(CFLAGS) -c $< -o $@
$(OBJ)/%.o: $(KERNEL)/%.s | $(OBJ)
	$(AVR_CC) $(CFLAGS) -x assembler-with-cpp -c $< -o $@
$(OBJ)/%.o: $(ROOT)/firmware/%.c | $(OBJ)
	$(AVR_CC) $(CFLAGS) -c $< -o $@
$(OUT)/.config-$(NAME): force-config
	@python3 $(ROOT)/tools/config_stamp.py $@ $(BROWSER_TEST) $(BROWSER_DIRECT) $(BROWSER_BAUD) $(ROM_BUILD)
$(OUT)/$(NAME).elf: $(OBJECTS) $(KERNEL)/browser_memory.x $(OUT)/.config-$(NAME)
	$(AVR_CC) $(LDFLAGS) $(OBJECTS) -o $@
$(OUT)/$(NAME).hex: $(OUT)/$(NAME).elf
	avr-objcopy -O ihex -R .eeprom $< $@
$(OUT)/packrom: $(ROOT)/tools/packrom.cpp
	$(CXX) -std=c++11 -O2 $< -o $@
$(OUT)/browser-assets.bin: $(ROOT)/tools/make_assets.py
	python3 $< $@
$(OUT)/$(NAME).uze: $(OUT)/$(NAME).hex $(PACKROM) $(OUT)/browser-assets.bin $(ROOT)/gameinfo.properties $(ROM_METADATA)
	cd $(OUT) && $(PACKROM) $(NAME).hex $(NAME).uze $(ROOT)/gameinfo.properties
size: $(OUT)/$(NAME).elf
	avr-size -C --mcu=atmega644 $<
test-rom:
	$(MAKE) -f $(ROOT)/Makefile BROWSER_TEST=1 all
direct-rom:
	$(MAKE) -f $(ROOT)/Makefile BROWSER_DIRECT=1 all
check-client:
	$(HOST_CC) -std=c99 -Wall -Wextra -Werror -I$(ROOT)/firmware $(ROOT)/firmware/protocol.c $(ROOT)/tests/test_client.c -o $(OUT)/test_client
	$(OUT)/test_client
check: all check-client
	python3 $(ROOT)/tests/test_input.py
	python3 $(ROOT)/tests/test_display.py
	python3 $(ROOT)/tests/test_link.py
	python3 $(ROOT)/tests/test_status.py
	python3 $(ROOT)/tests/test_apply_shared.py
	python3 $(ROOT)/tools/check_bundle.py $(OUT)/UZEBROWS.uze
	python3 $(ROOT)/tests/test_release.py
	python3 $(ROOT)/tests/test_publication.py
	python3 $(ROOT)/server/test_inline.py
	python3 $(ROOT)/server/test_redraw.py
	python3 $(ROOT)/server/test_server.py
	cd $(ROOT)/server && python3 -m unittest test_room_adapter.CliTests
clean:
	rm -rf $(OUT)/obj-* $(OUT)/*.o $(OUT)/*.elf $(OUT)/*.hex $(OUT)/*.map $(OUT)/*.uze $(OUT)/browser-assets.bin $(OUT)/test_client
-include $(OBJECTS:.o=.d)
.PHONY: all size check check-client test-rom direct-rom clean force-config
