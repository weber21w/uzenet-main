"""Local mode-2 kernel overlay; never edits the shared Uzebox checkout."""
from pathlib import Path
import sys
r = Path(__file__).resolve().parents[1]
k = Path(sys.argv[1])
out = r / 'build/kernel'
out.mkdir(parents=True, exist_ok=True)
sound = (k/'uzeboxSoundEngineCore.s').read_text()
sound = sound.replace('#include "soundMixerVsync.s"', '#include "../../network_kernel/soundMixerVsync.s"')
(out/'uzeboxSoundEngineCore.s').write_text(sound)
video = (k/'uzeboxVideoEngineCore.s').read_text()
mode = (k/'videoMode2/videoMode2.s').read_text()
# Keep sprite tables at their original size, but render/account for 200 lines.
for old,new in [('ldi r16,SCREEN_TILES_V*TILE_HEIGHT','ldi r16,FRAME_LINES'),
                ('subi r20,SCREEN_TILES_V*TILE_HEIGHT','subi r20,FRAME_LINES')]:
    assert mode.count(old)==1
    mode=mode.replace(old,new)
(out/'videoMode2.s').write_text(mode)
assert video.count('#include VMODE_ASM_SOURCE')==1
video=video.replace('#include VMODE_ASM_SOURCE','#include "videoMode2.s"')
needle = '\tcall VMODE_FUNC'
assert video.count(needle) == 1
# No change to the active raster: open the receive window after scanout returns.
line = next(x for x in video.splitlines() if needle in x)
video = video.replace(line, line+'\n\tldi ZL,1\n\tsts znet_window,ZL')
assert video.count('sync_end:') == 1
video = video.replace('sync_end:', 'sync_end:\n\tcall ZNetworkUartBlank\n')
video += '\n#include "../../network_kernel/network_uart.S"\n'
(out/'uzeboxVideoEngineCore.s').write_text(video)
