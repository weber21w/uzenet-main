#!/usr/bin/env python3
"""Verify the six rendered pocket regions against the user-supplied art."""
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
ACTUAL=ROOT/'docs/previews/pockets_actual_mode13.png'
REFERENCE=ROOT/'docs/previews/pockets_user_reference_native.png'

actual=Image.open(ACTUAL).convert('RGB').resize((192,96),getattr(Image, 'Resampling', Image).NEAREST)
reference=Image.open(REFERENCE).convert('RGB')
regions={
    'top-left':(0,0,16,16),
    'top-middle':(88,0,104,8),
    'top-right':(176,0,192,16),
    'bottom-left':(0,80,16,96),
    'bottom-middle':(88,88,104,96),
    'bottom-right':(176,80,192,96),
}
errors=[]
for name,box in regions.items():
    a=actual.crop(box)
    b=reference.crop(box)
    
    af=a.get_flattened_data() if hasattr(a,'get_flattened_data') else a.getdata()
    bf=b.get_flattened_data() if hasattr(b,'get_flattened_data') else b.getdata()
    mismatch=sum(pa!=pb for pa,pb in zip(af,bf))
    if mismatch:
        errors.append(f'{name}: {mismatch} mismatched pixels')
if errors:
    raise SystemExit('Pocket-art verification failed:\n  '+'\n  '.join(errors))
print('Pocket-art verification passed: all six openings match the supplied native reference.')
