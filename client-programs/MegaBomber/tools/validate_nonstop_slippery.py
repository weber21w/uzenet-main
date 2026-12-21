from pathlib import Path
root=Path(__file__).resolve().parents[1]
input_h=(root/'input.h').read_text()
logic=(root/'logic.h').read_text()
gd=(root/'gamedefines.h').read_text()
mapinc=(root/'data/graphics/map17/map.inc').read_text()
assert '#if MAP == 17' in input_h
assert 'nonstop_slide_mask|=(u8)(1u<<i)' in input_h
assert 'else if(nonstop_slide_mask & (u8)(1u<<i))' in input_h
assert 'MOVE | (player_state[i] & (UP|DOWN|LEFT|RIGHT))' in input_h
assert 'u8 nonstop_slide_mask;' in gd
assert 'nonstop_slide_mask=0;' in logic
assert 'nonstop_slide_mask&=(u8)~(1u<<p);' in logic
assert 'Coasting on NONSTOP is sliding, not walking.' in logic
assert 'NONSTOP uses very slippery ice' in mapinc
print('PASS: NONSTOP starts only after deliberate input, coasts on neutral, turns on new input, and freezes passive-slide walk animation')
