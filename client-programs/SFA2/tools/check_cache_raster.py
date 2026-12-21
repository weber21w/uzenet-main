"""Execute linked fixed-pose scanout with cycle-timed SPI and SRAM sources."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/cache'
sys.path.insert(0,str(ROOT.parent/'SpiRamTiles/tools'))
import test_scanout
from check_spi_scanout import SPI
class SPI4M(SPI):
    def io_write(self,port,value):
        data_transfer=port==0x2e and self.selected and self.phase>=4
        super().io_write(port,value)
        if data_transfer:
            assert 0<=self.addr-1<len(self.ram),'SPI address outside the configured chip'
            self.received=self.ram[self.addr-1]
test_scanout.artifact=lambda profile,suffix:OUT/('SFA2-cache'+suffix)
sym={p[-1]:int(p[0],16)&65535 for line in (OUT/'SFA2-cache.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
cpu=SPI4M('probe');rom=(OUT/'SFA2-cache.bin').read_bytes();cpu.flash[:len(rom)]=rom
pack=(OUT/'WALK.DAT').read_bytes();meta=json.loads((OUT/'assets.json').read_text())
from walk_reference import action_actors
from cache_reference import program_for
state=list(map(int,sys.argv[1:])) if len(sys.argv)>1 else [8,112,0,1,0,120]
actors,_=action_actors(state,meta)
program,top,bottom,expected=program_for(pack,state,actors,sym)
cpu.ram=bytearray(4*1024*1024)
cpu.ram[:len(pack)]=pack
cpu.mem[sym['cache_program']:sym['cache_program']+len(program)]=program
cpu.mem[sym['cache_top']]=top
cpu.mem[sym['cache_bottom']]=bottom
cpu.mem[sym['cache_camera']]=state[5]//2
cpu.mem[sym['walk_ready']]=1
cpu.mem[sym['walk_palette']:sym['walk_palette']+16]=pack[:16]
expected=bytes(pack[n] for b in expected for n in (b>>4,b&15))
cpu.run(sym['walk_video'],-1)
outputs=[(t,v) for t,port,v in cpu.outputs if port==8]
assert len(outputs)==192*161,len(outputs)
spacing=set();offsets=set();bad=0
for y in range(192):
    row=outputs[y*161:(y+1)*161]
    bad+=sum(a!=b for a,b in zip(bytes(v for _,v in row),expected[y*160:(y+1)*160]+b'\0'))
    spacing.update(b[0]-a[0] for a,b in zip(row,row[1:]));offsets.add(row[0][0]-cpu.syncs[y])
periods={b-a for a,b in zip(cpu.syncs,cpu.syncs[1:])}
report=dict(pixels_verified=30720,pixel_mismatches=bad,pixel_periods=sorted(spacing),line_periods=sorted(periods),first_hsync=cpu.syncs[0],first_pixel_after_hsync=sorted(offsets),spi_collisions=0)
print(json.dumps(report,indent=2))
assert bad==0;assert spacing=={9};assert periods=={1820};assert offsets=={298};assert cpu.syncs[0]==1357
report['passed']=True;(OUT/'raster-checks.json').write_text(json.dumps(report,indent=2))
