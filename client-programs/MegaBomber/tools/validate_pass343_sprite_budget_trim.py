#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
main=(root/'main.c').read_text()
vm=(root/'kernel/videoMode3/videoMode3.c').read_text()

# Active gameplay always has a normal raster.  The only code which intentionally
# suppresses the raster lives in the separate MEGABOMBER_INTRO loader build, so
# don't spend map-ROM bytes re-testing render_lines_count in the manual path.
logic=main.index('Logic();')
manual=main.index('manual_sprite_processing=1;', logic)
process=main.index('ProcessSprites();', manual)
fresh=main.index('WaitFreshVsync();', process)
assert 'render_lines_count' not in main[manual:fresh]
assert manual < process < fresh

vsv=vm.index('void VideoModeVsync()')
vbody=vm[vsv:]
assert '#ifndef MEGABOMBER_INTRO' in vbody
assert 'if(!manual_sprite_processing)' in vbody
segment=vbody[vbody.index('#ifndef MEGABOMBER_INTRO'):vbody.index('#endif', vbody.index('#ifndef MEGABOMBER_INTRO'))]
assert 'render_lines_count' not in segment
assert 'ProcessSprites();' in segment

# The actual raster-off owner remains confined to the intro/cold-loader build.
boot=(root/'bootfs.c').read_text()
assert '#ifdef MEGABOMBER_INTRO\n#define MB_BOOTFS_COLD_OWNER 1' in boot
assert '#else\n#define MB_BOOTFS_COLD_OWNER 0' in boot

print('PASS: gameplay manual sprite scheduling drops redundant raster checks; zero-line raster suppression remains intro-loader-only')
