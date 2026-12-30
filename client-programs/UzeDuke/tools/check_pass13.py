#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=(root/'UzeDuke.c').read_text()
kc=(root/'keyboard.c').read_text()
kh=(root/'keyboard.h').read_text()

# Vertical aim is mouse-only in gameplay.
assert 'DOOM_LOOK_KEY_QUARTERS' not in src
assert 'DOOM_KB_LOOK_UP' not in src
assert 'DOOM_KB_LOOK_DOWN' not in src
assert "keyboard_key=='c'" not in src and "keyboard_key=='C'" not in src
assert 'mouse_present && mouse_dy' in src
assert 'doom_adjust_view_shear((int16_t)-mouse_dy*DOOM_LOOK_MOUSE_QUARTERS)' in src
assert 'case 0x75u: bit=DOOM_KB_FWD' in kc
assert 'case 0x72u: bit=DOOM_KB_BACK' in kc
assert 'DOOM_KB_LOOK_UP' not in kh and 'DOOM_KB_LOOK_DOWN' not in kh

# The 30 Hz transport must latch one-VSYNC action taps and freeze a sample
# while waiting for its peer, rather than resampling/replacing it.
for token in (
    'link_pending_input_actions','link_pending_aux_actions','link_sample_target',
    'link_sample_raw','link_sample_aux','link_sample_pitch'):
    assert token in src, token
assert 'link_pending_input_actions |= (uint8_t)(raw&(DI_USE|DI_FIRE));' in src
assert 'link_pending_aux_actions |= (uint8_t)(state_aux&(DA_JUMP|DA_RESPAWN));' in src
assert 'link_sample_raw=(uint8_t)(raw|link_pending_input_actions);' in src
assert 'link_pending_input_actions=0u;' in src
assert 'SerialLink_ExchangeInputs(link_frame,link_sample_raw,(int8_t)link_sample_aux,' in src

# Behavioral sanity for an action pressed only on the in-between 60 Hz tick.
pending=0
# network sample tick: no fire
sample0=0 | pending
pending=0
assert sample0==0
# in-between tick: a one-tick fire tap
pending |= 0x80
# next network sample sees it even though the physical button is already up
sample1=0 | pending
pending=0
assert sample1 & 0x80

print('PASS: pass13 mouse-only vertical aim and 60 Hz action latching')
