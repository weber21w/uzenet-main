"""Verify one progress-bar loading line and no SPI access in the linked raster."""
import hashlib,json
from check_error_raster import NoSPI,sym,OUT

cpu=NoSPI('loading');rom=(OUT/'SFA2-walk.bin').read_bytes();cpu.flash[:len(rom)]=rom
bitmap=bytes([255]*10+[0]*10);cpu.mem[sym['bounds']:sym['bounds']+20]=bitmap
cpu.mem[sym['walk_error']]=255;cpu.mem[sym['render_lines_count']]=1
cpu.mem[sym['sync_pulse']]=152
cpu.run(sym['walk_video'],-1)
outputs=[(t,v) for t,p,v in cpu.outputs if p==8]
assert len(outputs)==161,len(outputs)
for y in range(1):
    row=outputs[y*161:(y+1)*161]
    wanted=bytes(7 if bitmap[y*20+x//8]&(128>>(x&7)) else 255 for x in range(160))+b'\0'
    assert bytes(v for _,v in row)==wanted,y
    assert {b[0]-a[0] for a,b in zip(row[:160],row[1:160])}=={9}
    assert row[0][0]-cpu.syncs[y]==298
assert len(cpu.syncs)==2 and cpu.syncs[0]==1357
assert {b-a for a,b in zip(cpu.syncs,cpu.syncs[1:])}=={1820}
assert {r-f for f,r in zip(cpu.syncs,cpu.sync_rises)}=={136}
assert cpu.mem[sym['sync_pulse']]==150
report=dict(passed=True,rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest(),lines=1,pixels_verified=160,spi_accesses=0,pixel_period=9,line_period=1820)
(OUT/'loading-raster-checks.json').write_text(json.dumps(report,indent=2));print(report)
