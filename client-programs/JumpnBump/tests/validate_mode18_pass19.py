#!/usr/bin/env python3
from pathlib import Path
import importlib.util
ROOT=Path(__file__).resolve().parents[1]
inc=(ROOT/'data'/'mode18_exact_bg.inc').read_text()
game=(ROOT/'JumpnBump.c').read_text()
packed=(ROOT/'data'/'mode18_row_vram_packed.bin').read_bytes()
edge=(ROOT/'data'/'mode18_edge_vram_packed.bin').read_bytes()
raw=(ROOT/'data'/'mode18_row_vram.bin').read_bytes()

assert '#define JNB_EXACT_ROW_STREAM_PACKED_BYTES 6352' in inc
assert 'jnb_exact_row_stream_packed' in inc
assert 'jnb_exact_edge_stream_packed' in inc
assert 'jnb_exact_tilemap_packed' not in inc
assert 'jnb_exact_tilerows_packed' not in inc
assert 'jnb_exact_tile_id' not in game
assert 'jnb_exact_row_id' not in game
assert 'jnb_exact_stream_u16' in game
assert 'jnb_exact_apply_row_op' in game
assert 'u16 *prev = m18_exact_edge_ptrs;' in game
assert len(packed)==6352
assert len(edge)==2194

spec=importlib.util.spec_from_file_location('build_assets', ROOT/'tools'/'build_assets.py')
ba=importlib.util.module_from_spec(spec); spec.loader.exec_module(ba)
ids=ba._unpack_row_vram(packed,44,264)
assert len(ids)==44*264
expect=[]
for i in range(0,len(raw),2):
    off=raw[i]|(raw[i+1]<<8)
    assert (off & 7)==0
    expect.append(off>>3)
assert ids==expect
edge_ids=ba._unpack_row_vram(edge,16,264)
assert len(edge_ids)==16*264
for sy in range(264):
    assert edge_ids[sy*16:(sy+1)*16] == ids[sy*44:sy*44+16]
assert 'jnb_exact_edge_stream_packed' in game
assert 'JNB_EXACT_EDGE_STREAM_WIDTH' in game
print('Mode 18 Pass 19 flash-row-stream codec: PASS')
print(f'  exact row metadata: 11835 -> {len(packed)+len(edge)} bytes ({11835-len(packed)-len(edge)} bytes recovered before decoder code)')
