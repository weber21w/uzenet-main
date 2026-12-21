"""Verify fatal-error video without any SPI or SD memory."""
import json
from check_fifo_raster import SPI4M, sym, OUT
class NoSPI(SPI4M):
    def io_write(self,port,value):
        assert port!=0x2e,'Fatal error renderer accessed SPI'
        super().io_write(port,value)
cpu=NoSPI('error');rom=(OUT/'SFA2-walk.bin').read_bytes();cpu.flash[:len(rom)]=rom
bitmap=bytes((i*73+19)&255 for i in range(1280))
cpu.mem[sym['bounds']:sym['bounds']+1280]=bitmap
cpu.mem[sym['render_lines_count']]=64;cpu.mem[sym['walk_error']]=2;cpu.mem[sym['sync_pulse']]=152
cpu.run(sym['walk_video'],-1)
outputs=[(t,v) for t,p,v in cpu.outputs if p==8]
assert len(outputs)==64*161,len(outputs)
spacing=set();offsets=set()
for y in range(64):
    row=outputs[y*161:(y+1)*161]
    wanted=bytes(255 if bitmap[y*20+x//8]&(128>>(x&7)) else 0 for x in range(160))+b'\0'
    assert bytes(v for _,v in row)==wanted,y
    spacing.update(b[0]-a[0] for a,b in zip(row,row[1:]))
    offsets.add(row[0][0]-cpu.syncs[y])
periods={b-a for a,b in zip(cpu.syncs,cpu.syncs[1:])}
report=dict(first_hsync=cpu.syncs[0],pixel_offsets=sorted(offsets),pixel_periods=sorted(spacing),line_periods=sorted(periods),pixels_verified=10240,spi_accesses=0)
print(json.dumps(report,indent=2))
assert spacing=={9} and periods=={1820}
assert offsets=={298} and cpu.syncs[0]==1357
assert {r-f for f,r in zip(cpu.syncs,cpu.sync_rises)}=={136}
assert cpu.mem[sym['sync_pulse']]==87
report['passed']=True;(OUT/'error-raster-checks.json').write_text(json.dumps(report,indent=2))
