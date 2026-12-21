"""Compare the actual linked mixer against offline previews for all PS1 clips."""
import json, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/audio-fifo'
sys.path.insert(0,str(ROOT.parent/'SpiRamTiles/tools'))
import audio_avr_model as model
from audio_codec import decode_precedent
model.artifact=lambda profile,suffix:OUT/('SFA2-walk'+suffix)
sym={p[-1]:int(p[0],16)&65535 for line in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
class Mixer(model.AVR):
    def io_read(self,port):return self.mem[32+port]
    def io_write(self,port,value):
        assert port!=0x2e, 'Audio decoder accessed SPI'
        self.mem[32+port]=value

cpu=Mixer('probe');rom=(OUT/'SFA2-walk.bin').read_bytes();cpu.flash[:len(rom)]=rom
meta=json.loads((OUT/'assets.json').read_text());pack=(OUT/'WALK.DAT').read_bytes()
results=[]
for clip in meta['audio_sfx_clips']:
    cpu.mem[:]=bytes(len(cpu.mem));cpu.r[:]=[0]*32
    packed=pack[clip['offset']:clip['offset']+clip['bytes']]
    for name,value in [('spiram_adpcm_sfx_active',1),('spiram_adpcm_spi_enabled',1),
                       ('spiram_adpcm_sfx_accumulator',128),('spiram_adpcm_sfx_volume',192),
                       ('audio_sfx_head',126)]:cpu.mem[sym[name]]=value
    cpu.mem[0x4a]=packed[0]  # GPIOR1, the currently playing packed byte
    cpu.mem[sym['spiram_adpcm_sfx_fifo']+1]=packed[1]
    a=sym['spiram_adpcm_sfx_refill_pairs'];cpu.mem[a:a+2]=(clip['pairs']-1).to_bytes(2,'little')
    a=sym['audio_sfx_ring'];cpu.mem[a:a+126]=packed[2:128]
    decoded=[]
    for _ in range(128):
        cpu.r[30]=2;cpu.run(sym['update_sound'],-1)
        decoded.append(cpu.mem[sym['spiram_adpcm_sfx_accumulator']])
    expected=decode_precedent(packed,2,128)
    assert bytes(decoded)==expected,(clip['name'],next((i,a,b) for i,(a,b) in enumerate(zip(decoded,expected)) if a!=b))
    assert cpu.mem[sym['audio_sfx_underruns']]==0
    results.append(dict(clip=clip['name'],samples_verified=128))
report=dict(passed=True,clips=results,total_samples_verified=128*len(results),audio_spi_accesses=0)
(OUT/'sfx-decoder-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='clips'},indent=2))
