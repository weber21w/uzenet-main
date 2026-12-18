"""Linked-AVR timing/pixel checks for native full and alternating scanout."""
from pathlib import Path
import json
import hashlib
import audio_avr_model as avr
R=Path(__file__).resolve().parents[1]; O=R/'build/adpcm'
avr.artifact=lambda profile,suffix:O/('Wolfenduino'+suffix)
sym={p[-1].split('.lto_priv')[0]:int(p[0],16)&65535 for l in (O/'Wolfenduino.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'Wolfenduino.bin').read_bytes()
class Video(avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):
        assert p!=0x2e, 'Video/audio ISR touched SPI'
        self.mem[32+p]=v
def cpu():
    c=Video('video');c.flash[:len(rom)]=rom
    c.mem[sym['front_buffer']:sym['front_buffer']+2]=sym['vm23_buffer_a'].to_bytes(2,'little')
    c.mem[sym['first_render_line']]=52;c.mem[sym['render_lines_count']]=128
    c.mem[sym['fg_color']]=255
    for i in range(1024):c.mem[sym['vm23_buffer_a']+i]=(i*37+i//128*13)&255
    return c
full=cpu();full.mem[sym['sync_pulse']]=200
full.run(sym['sync_hsync'],sym['no_render'])
rows=[x for x in full.outputs if x[1]==8]
assert len(rows)==128*129,len(rows)
fast=cpu();fast.mem[sym['vm23_scanline']]=1;fast.mem[sym['render_lines_count']]=129
phase_pixels=[]
for frame,phase in enumerate((0,1,0,1)):
    assert (fast.mem[sym['sync_flags']] & 2) == phase*2
    fast.outputs.clear();fast.syncs.clear()
    fast.cycles=0
    fast.mem[sym['sync_pulse']]=200
    fast.run(sym['sync_hsync'],sym['no_render'])
    assert not [x for x in fast.outputs if x[1]==8]
    if phase:
        fast.mem[sym['sync_pulse']]=199
        fast.cycles=1820
        fast.run(sym['sync_hsync'],sym['no_render'])
        assert not [x for x in fast.outputs if x[1]==8], 'Leading line must stay black'
    for y in range(64):
        fast.mem[sym['sync_pulse']]=199-y*2-phase
        fast.cycles=1820*(1+y*2+phase)
        fast.r[2:30]=[(i*19+y)&255 for i in range(2,30)]
        preserved=fast.r[2:30].copy()
        fast.run(sym['sync_hsync'],sym['no_render'])
        assert fast.r[2:30]==preserved, 'Fast ISR corrupted foreground registers'
        assert not fast.stack
    assert fast.mem[sym['vm23_sl_row']]==64, (frame,phase,fast.mem[sym['vm23_sl_row']],len(fast.outputs))
    assert (fast.mem[sym['sync_flags']] & 2) == (1-phase)*2
    frows=[x for x in fast.outputs if x[1]==8]
    assert len(frows)==64*129,len(frows)
    for y in range(64):
        expected=[255 if full.mem[sym['vm23_buffer_a']+(y//8)*128+x]&(1<<(y%8)) else 0 for x in range(128)]+[0]
        assert [v for _,_,v in rows[y*258:y*258+129]]==expected
        assert [v for _,_,v in rows[y*258+129:y*258+258]]==expected
        assert [v for _,_,v in frows[y*129:(y+1)*129]]==expected
        assert frows[y*129][0] == rows[y*258][0] + phase*1820
    assert set(t%1820 for t in fast.syncs)=={8}
    assert set(frows[i+1][0]-frows[i][0] for i in range(127))=={11}
    phase_pixels.append(frows[0][0])
assert set(b-a for a,b in zip(full.syncs,full.syncs[1:]))=={1820}
assert set(rows[i+1][0]-rows[i][0] for i in range(127))=={11}
single=cpu();single.mem[sym['render_lines_count']]=1;single.mem[sym['sync_pulse']]=200
single.mem[sym['fg_color']]=7
single.run(sym['sync_hsync'],sym['no_render'])
assert len([v for _,port,v in single.outputs if port==8])==129
swap=cpu()
swap.mem[sym['sBuffer']:sym['sBuffer']+2]=sym['vm23_buffer_b'].to_bytes(2,'little')
original=bytes(swap.mem[sym['vm23_buffer_a']:sym['vm23_buffer_b']+1024])
swap.run(sym['ArduboyDisplay'],0xffff)
assert int.from_bytes(swap.mem[sym['front_buffer']:sym['front_buffer']+2],'little')==sym['vm23_buffer_b']
assert int.from_bytes(swap.mem[sym['sBuffer']:sym['sBuffer']+2],'little')==sym['vm23_buffer_a']
assert bytes(swap.mem[sym['vm23_buffer_a']:sym['vm23_buffer_b']+1024])==original
report=dict(passed=True, rom_sha256=hashlib.sha256(rom).hexdigest(), swap_cycles=swap.cycles+4, full_first_pixel=rows[0][0],fast_first_pixel=phase_pixels[0], alternating_first_pixels=phase_pixels, alternating_frames=4,
    full_line_periods=sorted(set(b-a for a,b in zip(full.syncs,full.syncs[1:]))),
    fast_sync_offsets=sorted(set(t%1820 for t in fast.syncs)),
    full_pixel_periods=sorted(set(rows[i+1][0]-rows[i][0] for i in range(127))),
    fast_pixel_periods=sorted(set(frows[i+1][0]-frows[i][0] for i in range(127))))
(O/'scanout-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

