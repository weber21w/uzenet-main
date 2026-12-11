#!/usr/bin/env python3
from pathlib import Path
import json
ROOT=Path(__file__).resolve().parents[1]
s=(ROOT/'UzenetRadio.c').read_text()+(ROOT/'radio_mode3_ui.h').read_text()+(ROOT/'radio_network_task.h').read_text()
h=(ROOT/'radio_client_protocol.h').read_text()
l=(ROOT/'radio_jitter_layout.h').read_text()
meta=(ROOT/'official-rom.json').read_text()
assert '#define UR_FEATURE_BUTTONS       0x0200u' in h
assert '#define UR_FEATURE_ALL           0xffffu' in h
assert "UR_MSG_BUTTON          ((uint8_t)'Q')" in h
assert "UR_MSG_BUTTON_END      ((uint8_t)'W')" in h
assert 'UR_RADIO_BUTTON_BYTES           384UL' in l
assert 'UR_RADIO_BUTTON_BASE' in l
assert 'RADIO_BUTTON_COUNT          6u' in s
assert 'button_store(payload[1]' in s and 'radio_button_count = payload[1]' in s
assert 'PSTR("ButtonPlay ")' in s
assert 'PSTR("ButtonSetCurrent ")' in s
assert 'PSTR("ButtonSetFavorite ")' in s
assert 'PSTR("ButtonSetRecent ")' in s
assert 'PSTR("ButtonSetIndex ")' in s
assert 'button_pointer_slot' in s and 'play_radio_button(slot)' in s
assert "key >= '1' && key <= '6'" in s
assert 'radio_button_assign_modal' in s
assert 'button_cache_clear();' in s and 'send_button_request();' in s
assert json.loads(meta)['build'] >= 4
print('PASS: six assignable Radio Buttons protocol, cache, input, and build identity')

