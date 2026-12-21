"""Verify connected creases preserve faces, colors, silhouettes and blade art."""
from pathlib import Path
from PIL import Image
import hashlib,json,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tools'))
from blade_masks import CHEST_BLADE,CHEST_POSES,steel_points
details=json.loads((R/'data/fighter-details.json').read_text())
skin=(255,182,145,255);black=(0,0,0,255);total=0
for name,record in details['frames'].items():
    original_path=R/f'reference/flat-fighters/{name}.png'
    assert hashlib.sha256(original_path.read_bytes()).hexdigest()==record['original_sha256']
    original=Image.open(original_path).convert('RGBA');actual=Image.open(R/f'resources/gfx/{name}.png').convert('RGBA')
    assert original.size==actual.size
    l,t,r,b=record['face'];points=set(map(tuple,record['points']));changed=set()
    for y in range(original.height):
        for x in range(original.width):
            before=original.getpixel((x,y));after=actual.getpixel((x,y))
            if before==after:continue
            changed.add((x,y));assert before==skin and after==black
            assert not(l<=x<r and t<=y<b),'Face changed: '+name
    assert changed==points and len(points)>=2
    assert set(actual.getdata())<=set(original.getdata())
    for stroke in record['strokes']:
        assert len(stroke)>=2
        assert all(max(abs(a[0]-b[0]),abs(a[1]-b[1]))==1 for a,b in zip(stroke,stroke[1:])),name
        assert set(map(tuple,stroke))<=points
    assert not(points&set(steel_points(actual,name))),name
    total+=len(points)
for name in CHEST_POSES:
    image=Image.open(R/f'resources/gfx/{name}.png').convert('RGBA')
    mask=set(steel_points(image,name))
    assert all(p in mask for p in CHEST_BLADE if image.getpixel(p)[:3] in ((109,109,145),(72,72,72)))
    # Independent endpoints: the metal must reach the hand, including the
    # exposed grip below its black outline; never recolor fingers or outlines.
    assert {(14,39),(14,40),(15,42),(15,43)} <= mask,name
    assert (14,42) not in mask and (14,41) not in mask,name
report=dict(passed=True,poses=len(details['frames']),pixels=total,faces_unchanged=True,
            silhouettes_unchanged=True,existing_palette_only=True,connected_strokes=True,
            chest_blade_poses=sorted(CHEST_POSES),muscle_pixels_never_metal=True)
(R/'build/fighter-details/check.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
