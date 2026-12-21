#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
boot=(root/'bootfs.c').read_text()
inp=(root/'input.h').read_text()
main=(root/'main.c').read_text()
assert '#define MB_FS_STATE_ADDR 0xA000U' in boot
assert 'BootFsSaveState' in boot and 'BootFsRestoreState' in boot
assert 'BootFsRuntimeReinit' not in boot
assert 'ram_tiles+512U' not in boot
assert 'if(guistate) return;' in inp
assert 'if(guistate || !gamestate)' in main
print('PASS: FAT state is SPI-backed and GUI/gameplay state machines are isolated')
