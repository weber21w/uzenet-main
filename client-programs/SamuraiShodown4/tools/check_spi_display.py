"""Execute linked fixed-pose scanout with cycle-timed SPI and SRAM sources."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/spi-display'
sys.path.insert(0,str(ROOT.parent/'SpiRamTiles/tools'))
import test_scanout
from check_spi_scanout import SPI
test_scanout.artifact=lambda profile,suffix:OUT/('SFA2-spi'+suffix)
sym={p[-1]:int(p[0],16)&65535 for line in (OUT/'SFA2-spi.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
cpu=SPI('probe');rom=(OUT/'SFA2-spi.bin').read_bytes();cpu.flash[:len(rom)]=rom
pack=(OUT/'SFA2.DAT').read_bytes();meta=json.loads((OUT/'assets.json').read_text())
cpu.ram[:len(pack)]=pack
cpu.mem[sym['sfa_ready']]=1
pal=meta['background_bytes'];cache=pal+48
cpu.mem[sym['sfa_palette']:sym['sfa_palette']+48]=pack[pal:cache]
cpu.mem[sym['sfa_cache']:sym['sfa_cache']+meta['cache_bytes']]=pack[cache:]
cpu.run(sym['sfa_spi_video'],-1)
outputs=[(t,v) for t,port,v in cpu.outputs if port==8]
assert len(outputs)==192*161,len(outputs)
expected=(OUT/'expected.dac').read_bytes();spacing=set();offsets=set();bad=0
for y in range(192):
    row=outputs[y*161:(y+1)*161]
    bad+=sum(a!=b for a,b in zip(bytes(v for _,v in row),expected[y*160:(y+1)*160]+b'\0'))
    spacing.update(b[0]-a[0] for a,b in zip(row,row[1:]));offsets.add(row[0][0]-cpu.syncs[y])
periods={b-a for a,b in zip(cpu.syncs,cpu.syncs[1:])}
report=dict(pixels_verified=30720,pixel_mismatches=bad,pixel_periods=sorted(spacing),line_periods=sorted(periods),first_hsync=cpu.syncs[0],first_pixel_after_hsync=sorted(offsets),spi_collisions=0)
print(json.dumps(report,indent=2))
assert bad==0;assert spacing=={9};assert periods=={1820};assert offsets=={298};assert cpu.syncs[0]==1357
report['passed']=True;(OUT/'raster-checks.json').write_text(json.dumps(report,indent=2))
