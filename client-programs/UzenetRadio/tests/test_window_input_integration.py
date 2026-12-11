#!/usr/bin/env python3
from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = (root / "UzenetRadio.c").read_text()
makefile = (root / "default" / "Makefile").read_text()
layout = (root / "radio_jitter_layout.h").read_text()

ui = (root / "radio_mode3_ui.h").read_text()
assert "-DVIDEO_MODE=3" in makefile and "-DRESOLUTION_EXT=1" in makefile
assert "-DVRAM_TILES_H=32" in makefile
assert "sprites[0].tileIndex=RADIO_TILE_CURSOR" in source
assert "draw_list_rows();" in ui
assert "text_editor_modal" in source and "RADIO BROWSER SEARCH" in source
assert "radio_vsync_keyboard_poll" in source
assert "SetUserPostVsyncCallback(&radio_vsync_keyboard_poll)" in source
assert "KeyboardPoll();" in source and "KeyboardGetKey(true)" in source
assert "radio_read_controllers" in source and "ur_decode_dual_input" in source
# The custom P1 read still clocks the mouse extension as one uninterrupted
# transaction; P2 keyboard polling is now the UzeSpy-style post-VSync callback.
poll_body = source[source.index("static void radio_input_poll(void)\n{"):source.index("static uint16_t radio_input_buttons")]
assert "KeyboardPoll();" not in poll_body
assert "radio_read_controllers(standard,extended)" in poll_body
assert poll_body.index("controller_bus_busy = 1u") < poll_body.index("radio_read_controllers(standard,extended)")
assert poll_body.index("ur_decode_dual_input") < poll_body.index("controller_bus_busy = 0u")
assert "if(!controller_bus_busy && !mouse_present) KeyboardPoll();" in source
assert "editor_save_rect" in source and "editor_restore_rect" in source
modal = source[source.index("static uint8_t text_editor_modal"):source.index("static void favorite_rename_editor")]
assert "ClearVram();" not in modal
assert "UR_RADIO_HANDOFF_BASE" in source
assert "RADIO_SEARCH_MAX         16u" in source
assert "RADIO_FAVORITE_MAX       16u" in source
assert "list_view_top()" in source
assert "uart_send_decimal_u8(index)" in source
assert "UR_RADIO_DISPLAY_BYTES          640UL" in layout
assert "UR_RADIO_STATUS_BASE" in layout and "UR_RADIO_METADATA_BASE" in layout and "UR_RADIO_BUTTON_BASE" in layout
assert "UR_RADIO_SEARCH_BYTES          1024UL" in layout
assert "UR_RADIO_HISTORY_HALF           256UL" in layout
assert "-DCONTROLLERS_VSYNC_READ=0" in makefile
assert "keyboard.o" in makefile
assert "UART_RX_BUFFER_SIZE=2" in makefile  # unused stock ring
assert '#include "radio_uart_config.h"' in (root / "radio_uart.h").read_text()
assert '#include "../radio_uart_config.h"' in (root / "radioMixer/soundMixerRadio.s").read_text()
assert "UART_TX_BUFFER_SIZE=2" in makefile
assert "verify_sram.py" in makefile and "SRAM_RESERVE ?= 256" in makefile
assert "radio_wait_vsync_pump" in source and "GetVsyncFlag()" in source
assert "draw_scrolling_spi_line" in source and "UR_RADIO_METADATA_BASE" in source
assert "SNES_MOUSE=1" not in makefile

assert "char status_text" not in source and "char metadata_text" not in source
assert "draw_control_bar" in ui
assert "draw_radio_buttons" in ui and "RADIO_BUTTON_COUNT          6u" in source
assert "ButtonPlay " in source and "ButtonSetCurrent " in source and "ButtonSetIndex " in source
assert "KB_FLAG_CTRL" in source and "radio_button_assign_modal" in source
assert "favorite_rename_editor" in source and "send_favorite_delete" in source and "send_favorite_restore" in source
assert "BTN_SR" in source and "search_text_editor();" in source
print("PASS: UzeSpy-style popup editor, VSync keyboard, custom mouse, and 16-entry list integration")

