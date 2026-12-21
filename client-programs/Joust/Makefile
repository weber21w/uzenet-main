CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O2 -I. -Iinclude -Iuzebox -Igenerated
LDFLAGS ?=
PYTHON ?= python3
CFLAGS += -MMD -MP

SRC := $(wildcard src/*.c) $(wildcard uzebox/*.c)
CORE_SRC := $(filter-out src/main.c,$(SRC))
OBJ := $(SRC:.c=.o)
CORE_OBJ := $(CORE_SRC:.c=.o)
TEST_OBJ := tests/gameplay_tests.o
BIN := joust7800_port
TEST_BIN := joust7800_tests
ASSET_TOOL := tools/emit_uzebox_assets_from_png.py
MODE13_PALETTE_TOOL := tools/mode13_palette.py
MODE13_ASSET_TEST := tools/test_mode13_assets.py
ASCII_FONT_TOOL := tools/joust_ascii_font.py
ASCII_FONT_HEADER := generated/joust_ascii_font.h
TEXT_TEST_BIN := generated/native_text_test
PPM_TO_PNG_TOOL := tools/ppm_to_png.py
ASSET_INPUTS := $(wildcard assets_png/*.png) $(wildcard assets_png/*.json)
ASSET_GEN_DIR := generated
ASSET_HEADER := $(ASSET_GEN_DIR)/joust_uzebox_asset_banks.h
ASSET_INC := $(ASSET_GEN_DIR)/joust_uzebox_asset_banks.inc
PREVIEW_TOOL := tools/dump_uzebox_preview
PREVIEW_OBJ := tools/dump_uzebox_preview.o
PREVIEW_ASCII := $(ASSET_GEN_DIR)/joust_uzebox_preview.txt
PREVIEW_PPM := $(ASSET_GEN_DIR)/joust_uzebox_preview.ppm
PREVIEW_PNG := $(ASSET_GEN_DIR)/joust_uzebox_preview.png
PREVIEW_4X_PNG := $(ASSET_GEN_DIR)/joust_uzebox_preview_4x.png
PALETTE_PPM := $(ASSET_GEN_DIR)/joust_mode13_palette.ppm
PALETTE_PNG := $(ASSET_GEN_DIR)/joust_mode13_palette.png
PALETTE_REPORT := $(ASSET_GEN_DIR)/joust_mode13_palette.txt
GFX_OUT_DIR ?= assets_png
GFX_ROM ?=
GFX_ASM ?=
GFX_DECODE_PROFILE ?= pairs_msb
GFX_RIP_FLAGS ?=
UZEBOX_USE_MODE24_RLE ?= 0
CFLAGS += -DJOUST_UZEBOX_USE_MODE24_RLE=$(UZEBOX_USE_MODE24_RLE)
UZEBOX_PORT_BIN := joust_uzebox_port_stub
UZEBOX_HELPER_OBJ := joust_uzebox_input.o joust_uzebox_runtime.o
UZEBOX_VIDEO3_OBJ := joust_video_mode3like.o
UZEBOX_VIDEO24_OBJ := joust_video_mode24_rle.o videoMode24_stub.o
ifeq ($(UZEBOX_USE_MODE24_RLE),1)
UZEBOX_VIDEO_OBJ := $(UZEBOX_VIDEO24_OBJ)
else
UZEBOX_VIDEO_OBJ := $(UZEBOX_VIDEO3_OBJ)
endif
TEST_VIDEO_OBJ := $(UZEBOX_VIDEO3_OBJ) $(UZEBOX_VIDEO24_OBJ)
UZEBOX_PORT_OBJ := joust_main.o $(UZEBOX_VIDEO_OBJ) $(UZEBOX_HELPER_OBJ)

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(OBJ) $(LDFLAGS) -o $@

$(UZEBOX_PORT_BIN): CFLAGS += -DJOUST_UZEBOX_DESKTOP_STUB=1
$(UZEBOX_PORT_BIN): $(CORE_OBJ) $(UZEBOX_PORT_OBJ)
	$(CC) $(CORE_OBJ) $(UZEBOX_PORT_OBJ) $(LDFLAGS) -o $@

$(TEST_BIN): $(CORE_OBJ) $(TEST_OBJ) joust_uzebox_input.o $(TEST_VIDEO_OBJ)
	$(CC) $(CORE_OBJ) $(TEST_OBJ) joust_uzebox_input.o $(TEST_VIDEO_OBJ) $(LDFLAGS) -o $@

test: $(TEST_BIN) $(TEXT_TEST_BIN)
	./$(TEST_BIN)
	./$(TEXT_TEST_BIN)

$(TEXT_TEST_BIN): tests/native_text_test.c tools/native_mode13_text.h include/joust_text.h $(ASCII_FONT_HEADER)
	$(CC) $(CFLAGS) -I../../kernel/videoMode13 $< -o $@

joust_video_mode3like.o: $(ASSET_HEADER)
uzebox/joust_uzebox_debug.o: $(ASSET_HEADER)

$(ASSET_HEADER) $(ASSET_INC) $(PALETTE_PPM) $(PALETTE_REPORT) $(ASCII_FONT_HEADER): $(ASSET_TOOL) $(MODE13_PALETTE_TOOL) tools/joust_color_quantizer.py assets/joust_mode13_palette.json $(ASCII_FONT_TOOL) $(ASSET_INPUTS)
	mkdir -p $(ASSET_GEN_DIR)
	$(PYTHON) $(ASSET_TOOL) --assets="$(GFX_OUT_DIR)" --out="$(ASSET_GEN_DIR)"

$(PREVIEW_TOOL): $(CORE_OBJ) $(PREVIEW_OBJ) $(ASSET_HEADER)
	$(CC) $(CORE_OBJ) $(PREVIEW_OBJ) $(LDFLAGS) -o $@

$(PREVIEW_ASCII) $(PREVIEW_PPM): $(PREVIEW_TOOL)
	mkdir -p $(ASSET_GEN_DIR)
	./$(PREVIEW_TOOL) $(ASSET_GEN_DIR)

assets:
	mkdir -p $(ASSET_GEN_DIR)
	$(PYTHON) $(ASSET_TOOL) --assets="$(GFX_OUT_DIR)" --out="$(ASSET_GEN_DIR)"
	$(PYTHON) tools/emit_joust_title.py

$(PREVIEW_PNG): $(PREVIEW_PPM) $(PPM_TO_PNG_TOOL)
	$(PYTHON) $(PPM_TO_PNG_TOOL) $< $@

$(PREVIEW_4X_PNG): $(PREVIEW_PPM) $(PPM_TO_PNG_TOOL)
	$(PYTHON) $(PPM_TO_PNG_TOOL) --scale 4 $< $@

$(PALETTE_PNG): $(PALETTE_PPM) $(PPM_TO_PNG_TOOL)
	$(PYTHON) $(PPM_TO_PNG_TOOL) $< $@

mode13-assets-check: assets
	$(PYTHON) tools/test_gfx_ripper.py
	$(PYTHON) $(MODE13_ASSET_TEST) --assets "$(GFX_OUT_DIR)"

preview: $(PREVIEW_ASCII) $(PREVIEW_PPM) $(PREVIEW_PNG) $(PREVIEW_4X_PNG) $(PALETTE_PNG) $(PALETTE_REPORT)

rip-gfx:
	mkdir -p $(GFX_OUT_DIR)
	$(PYTHON) tools/rip_7800_gfx.py --out "$(GFX_OUT_DIR)" --decode-profile "$(GFX_DECODE_PROFILE)" $(GFX_RIP_FLAGS) $(if $(GFX_ROM),--rom "$(GFX_ROM)",) $(if $(GFX_ASM),--asm "$(GFX_ASM)",)

uzebox-port-check:
	$(MAKE) -B $(UZEBOX_PORT_BIN) UZEBOX_USE_MODE24_RLE=$(UZEBOX_USE_MODE24_RLE)
	./$(UZEBOX_PORT_BIN)

native:
	$(MAKE) -C default native

parity-check:
	$(PYTHON) tools/check_port_parity.py --cc "$(CC)"

network-check:
	$(PYTHON) tools/check_joust_network.py

-include $(OBJ:.o=.d) $(TEST_OBJ:.o=.d) $(TEST_VIDEO_OBJ:.o=.d) $(UZEBOX_HELPER_OBJ:.o=.d) $(TEXT_TEST_BIN).d

clean:
	rm -f $(TEXT_TEST_BIN) $(TEXT_TEST_BIN).d $(ASCII_FONT_HEADER)
	rm -f $(OBJ) $(TEST_OBJ) $(PREVIEW_OBJ) $(UZEBOX_PORT_OBJ) $(UZEBOX_VIDEO3_OBJ) $(UZEBOX_VIDEO24_OBJ) $(BIN) $(TEST_BIN) $(UZEBOX_PORT_BIN) $(PREVIEW_TOOL) $(ASSET_HEADER) $(ASSET_INC) $(PREVIEW_ASCII) $(PREVIEW_PPM) $(PREVIEW_PNG) $(PREVIEW_4X_PNG) $(PALETTE_PPM) $(PALETTE_PNG) $(PALETTE_REPORT)

.PHONY: all clean test assets mode13-assets-check preview rip-gfx uzebox-port-check native parity-check network-check
