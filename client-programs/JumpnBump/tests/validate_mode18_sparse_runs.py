from pathlib import Path
src=Path(__file__).resolve().parents[1]/'rcproam_spivram_mode.c'
s=src.read_text()
start=s.index('#else /* M18_DISPLAY_LIST */')
body=s[start:]
needle='if(!touched){'
assert needle in body
pos=body.index(needle)
end=body.index('memset(row_tile_index,0xff,sizeof(row_tile_index));', pos)
fast=body[pos:end]
assert 'RCPROAM_VM_ROW_END' in fast
assert 'm18_build_hot_run' in fast
assert 'continue;' in fast
assert 'run++;' in fast
assert 'line=(uint8_t)(line+run_len);' in fast
print('mode18 sparse display-list run fast path: PASS')
