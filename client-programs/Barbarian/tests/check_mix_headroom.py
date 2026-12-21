"""Check linked mixer saturation and prove production gain headroom.

Wide signed reference arithmetic is independent of AVR's biased-byte sum.
Exercise every byte value on each input with the other inputs at extremes,
both at production gains and deliberately excessive gains.
"""
from pathlib import Path
import itertools,json,hashlib,re,wave,argparse
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
parser=argparse.ArgumentParser()
parser.add_argument('--capture-dir',type=Path,default=R/'build/startup-check')
args=parser.parse_args()
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
sym={p[-1]:int(p[0],16)&65535 for line in (O/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
header=(R/'platform/audio.h').read_text()
gain=lambda name:int(re.search(r'#define '+name+r' (\d+)',header)[1])
production=(gain('BARB_AUDIO_MUSIC_GAIN'),gain('BARB_AUDIO_SFX_GAIN'),gain('BARB_AUDIO_SFX_GAIN'))
assert sum(production)<=240
# Each gain is positive and each scaled lane is monotone, so endpoints prove
# the bound for all 256^3 possible input triples, not just the sampled cases.
low=128-sum(g//2 for g in production)
high=128+sum(255*g//256-g//2 for g in production)
assert 0<low<=high<255,(low,high)
class Mix(avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):raise AssertionError('Unexpected IO')
cpu=Mix('three');cases=0;clamped=0
for gains in (production,(255,255,255),(255,0,255),(0,255,255),(0,0,0)):
    for moving in range(3):
        for ends in itertools.product((0,128,255),repeat=2):
            for value in range(256):
                values=list(ends);values.insert(moving,value)
                cpu.mem[:]=bytes(len(cpu.mem));cpu.r[:]=[0]*32
                cpu.r[20:23]=values;cpu.stack=[];cpu.calls=[];cpu.cycles=0
                for name,g in zip(('spiram_adpcm_music_volume','spiram_adpcm_sfx_volume','spiram_adpcm_sfx_volume+1'),gains):
                    address=sym[name] if name in sym else sym['spiram_adpcm_sfx_volume']+1
                    cpu.mem[address]=g
                wide=128+sum(x*g//256-g//2 for x,g in zip(values,gains))
                expected=max(0,min(255,wide));cpu.run(sym['audio_mix_three'],-1)
                assert cpu.mem[0xb3]==expected,(gains,values,wide,cpu.mem[0xb3])
                assert cpu.r[1]==0 and not cpu.calls and not cpu.stack
                if gains==production:assert low<=cpu.mem[0xb3]<=high
                clamped+=wide!=expected;cases+=1
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest(),
    gains=list(production),all_16777216_production_inputs_bound=[low,high],
    linked_cases=cases,deliberate_overdrive_clamps=clamped,wraparound=False)
preview=R/'build/sid/previews/song-02.wav' if (R/'data/sid-catalog.json').exists() else R/'build/sid/sid-synth-preview.wav'
for name,path in [('preview',preview),('avr_capture',args.capture_dir/'round-intro-pwm.wav')]:
    with wave.open(str(path)) as w:data=w.readframes(w.getnframes())
    report[name]=dict(minimum=min(data),maximum=max(data),rail_samples=sum(v in (0,255) for v in data))
    if name=='avr_capture':
        report[name]['rom_sha256']=json.loads((args.capture_dir/'results.json').read_text())['rom_sha256']
        assert report[name]['rom_sha256']==report['rom_sha256'],'Audio capture belongs to another ROM'
out=R/'build/audio-check/mix-headroom.json';out.write_text(json.dumps(report,indent=2)+'\n');print(report)
