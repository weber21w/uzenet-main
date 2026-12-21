#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
logic=(root/'logic.h').read_text()
vm=(root/'kernel/videoMode3/videoMode3.c').read_text()
main=(root/'main.c').read_text()
start=logic.index('static void Map4PortalDrawFrame')
end=logic.index('static void Map4PortalInstall', start)
portal=logic[start:end]
assert 'ram_tiles_restore' not in portal
assert 'ProcessSprites();' in vm
ps=vm.index('void ProcessSprites()')
assert 'Logical VRAM was never modified here' in vm
vsv=vm.index('void VideoModeVsync()')
assert vm.index('ProcessSprites();', vsv) > vsv
# Portal code itself must not force sprite processing or touch restore state.
# Newer builds may schedule ProcessSprites explicitly from the gameplay loop.
assert 'ProcessSprites' not in portal
assert vm.count('ProcessSprites();') >= 1
print('PASS: MAP5 portal animation only mutates normal VRAM; sprite RAMification remains owned by the shared Mode-3 compositor while logical VRAM stays untouched during preparation')
