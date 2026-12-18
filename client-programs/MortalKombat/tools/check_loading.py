"""Cycle-check SFA2's loading raster in the linked MK firmware, without SPI."""
import hashlib,json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors'
import audio_avr_model as test_scanout
test_scanout.artifact=lambda profile,suffix:OUT/('MK'+suffix)
symbols={p[-1]:int(p[0],16)&65535 for line in (OUT/'MK.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
class NoSPI(test_scanout.AVR):
    def io_write(self,port,value):assert port!=0x2e,'Loading raster accessed SPI'
    def io_read(self,port):
        assert port!=0x2e,'Loading raster accessed SPI'
        return self.mem[32+port]
for fill in (0,1,79,80,81,159,160):
    cpu=NoSPI('loading');cpu.flash[:]=(OUT/'MK.bin').read_bytes().ljust(65536,b'\0')
    bits=bytes(sum(128>>bit for bit in range(8) if b*8+bit<fill) for b in range(20))
    cpu.mem[symbols['mk_load_bitmap']:symbols['mk_load_bitmap']+20]=bits
    cpu.mem[symbols['walk_error']]=255;cpu.mem[symbols['render_lines_count']]=1
    cpu.mem[symbols['sync_pulse']]=120
    cpu.run(symbols['walk_video'],-1)
    pixels=[(t,v) for t,p,v in cpu.outputs if p==8]
    assert [v for t,v in pixels]==[7]*fill+[255]*(160-fill)+[0],fill
    assert {b[0]-a[0] for a,b in zip(pixels[:159],pixels[1:160])}=={9}
    assert len(cpu.syncs)==2 and cpu.syncs[1]-cpu.syncs[0]==1820,(cpu.syncs,pixels[0][0]-cpu.syncs[0])
report=dict(passed=True,progress_values=7,pixels_checked=1120,pixel_cycles=9,line_cycles=1820,spi_accesses=0,colors={'filled':'red','remaining':'white'})
report['rom_sha256']=hashlib.sha256((OUT/'MORTALK1.UZE').read_bytes()).hexdigest()
(OUT/'loading-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))

