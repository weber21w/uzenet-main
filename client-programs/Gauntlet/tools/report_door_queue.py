"""Record door-queue savings and the bounded gameplay check."""
import hashlib,json,subprocess
from pathlib import Path
from uze_assets import verify
root=Path(__file__).resolve().parents[1];out=root/'build/door-queue-asm';firmware=root/'default'
def read(p):return json.loads(p.read_text())
sha=hashlib.sha256((firmware/'GAUNT128.UZE').read_bytes()).hexdigest()
unit=read(out/'test.json');emulator=read(out/'emulator.json')
assert unit['passed'] and emulator['passed'] and emulator['binary_sha256']==sha
assert min(emulator['cycle_savings'].values())>0
tas=read(root/'build/deadline-optimization/tas-proof.json');assert tas['passed']
bench=root/'build/monster-animation';count=120
before=read(bench/'interactions-cardinal/profile.json');after=read(bench/'door-queue-cardinal/profile.json')
a=read(bench/'interactions-cardinal/state-trace.json');b=read(bench/'door-queue-cardinal/state-trace.json')
assert after['binary_sha256']==sha and after['updates']==count and a['fields']==b['fields']
assert len(a['states'])==len(b['states'])==count
assert after['missed_frames']==after['partial_frames']==after['black_frames']==0
shared=0
for old,new in zip(a['states'],b['states']):
    assert old['tick']==new['tick'] and old['state_sha256']==new['state_sha256'],(old,new)
    if 'world_sha256' in old and 'world_sha256' in new:
        assert old['world_sha256']==new['world_sha256'];shared+=1
nm='C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-nm.exe'
sizes={}
for label,d in [('before',out/'before'),('after',firmware)]:
    rows=subprocess.check_output([nm,'-S',str(d/'Gauntlet.elf')],text=True).splitlines()
    sizes[label]={v[3]:int(v[1],16) for line in rows if len(v:=line.split())==4 and v[3] in ['EraseDoor','OpenKeyDoors','OpenNextDoor','MonstersTick']}
memory=read(firmware/'memory.json');before_memory=read(out/'before/memory.json')
assert memory['sram']==before_memory['sram'] and memory['flash']<=61440
keys=['average_cycles','max_cycles','missed_frames','partial_frames','black_frames']
result=dict(passed=True,binary_sha256=sha,memory=memory,before_memory=before_memory,
    flash_saved=before_memory['flash']-memory['flash'],routine_sizes=sizes,
    fixture=dict(level=9,players=2,updates=count,states_equal=True,shared_full_spi_snapshots=shared,
        before={k:before[k] for k in keys},after={k:after[k] for k in keys}),
    unit=unit,emulator=emulator,tas_sections=tas['tas_sections_byte_identical'],
    assets=verify((firmware/'GAUNT128.UZE').read_bytes(),firmware),published=False,
    gameplay_limits_or_rules_changed=False)
(out/'summary.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:v for k,v in result.items() if k not in ['emulator','tas_sections']},indent=2))
