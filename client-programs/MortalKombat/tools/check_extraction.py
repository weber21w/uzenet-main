"""Compare decoded clean stage pixels with independent emulator screenshots."""
import json
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
ROOT=Path(__file__).resolve().parents[1]
report=[]
for name,f in [('courtyard',11700),('goros-lair',5700),('the-pit',8100)]:
    path=ROOT/f'build/attract-survey/{f:06d}.vdp';v=VDP(path)
    decoded=np.asarray(v.background());original=np.asarray(Image.open(path.with_suffix('.png')).convert('RGB'))
    visible=np.asarray(v.sprite_canvas(v.sprites()))[:,:,3]==0
    # HUD/window is intentionally excluded from the clean stage decoder.
    visible[:32]=False
    bad=np.any(decoded!=original,axis=2)&visible
    report.append(dict(stage=name,pixels_checked=int(visible.sum()),mismatches=int(bad.sum())))
print(json.dumps(report,indent=2))
(ROOT/'build/actors/extraction-checks.json').write_text(json.dumps(report,indent=2))
assert all(r['mismatches']==0 for r in report), 'Background decoder differs from source'
