"""Verify the linked AVR still-frame raster's pixels and cycle cadence."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/display'
sys.path.insert(0,str(ROOT.parent/'SpiRamTiles/tools'))
import test_scanout
test_scanout.artifact=lambda profile,suffix:OUT/('SFA2-still'+suffix)
symbols={p[-1]:int(p[0],16) for line in (OUT/'SFA2-still.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
cpu=test_scanout.AVR('still');rom=(OUT/'SFA2-still.bin').read_bytes();cpu.flash[:len(rom)]=rom
cpu.run(symbols['sfa_still_video'],symbols['sfa_still_end'])
outputs=[(t,v) for t,port,v in cpu.outputs if port==8]
assert len(outputs)==192*161
expected=(OUT/'picture.bin').read_bytes()
spacing=set();offsets=set()
for y in range(192):
    row=outputs[y*161:(y+1)*161]
    assert bytes(v for _,v in row)==expected[y*160:(y+1)*160]+b'\0',y
    spacing.update(b[0]-a[0] for a,b in zip(row,row[1:]))
    offsets.add(row[0][0]-cpu.syncs[y])
periods={b-a for a,b in zip(cpu.syncs,cpu.syncs[1:])}
report=dict(pixels_verified=30720,pixel_periods=sorted(spacing),line_periods=sorted(periods),first_pixel_after_hsync=sorted(offsets))
print(json.dumps(report,indent=2))
assert spacing=={9};assert periods=={1820};assert offsets=={298}
report['passed']=True
(OUT/'raster-checks.json').write_text(json.dumps(report,indent=2))
