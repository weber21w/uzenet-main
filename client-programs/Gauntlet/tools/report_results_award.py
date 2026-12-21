"""Record focused results-award verification without claiming a new benchmark."""
import hashlib,json,subprocess
from pathlib import Path
from uze_assets import verify
root=Path(__file__).resolve().parents[1];out=root/'build/results-award-asm';firmware=root/'default'
def read(p):return json.loads(p.read_text())
blob=(firmware/'GAUNT128.UZE').read_bytes();sha=hashlib.sha256(blob).hexdigest()
unit=read(out/'test.json');emulator=read(out/'emulator.json');configs=read(out/'configs.json')
tas=read(root/'build/deadline-optimization/tas-proof.json')
assert unit['passed'] and emulator['passed'] and configs['passed'] and tas['passed']
assert emulator['binary_sha256']==sha and min(emulator['cycle_savings'].values())>0
nm='C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-nm.exe'
sizes={}
for label,d in [('before',out/'before'),('after',firmware)]:
    rows=subprocess.check_output([nm,'-S',str(d/'Gauntlet.elf')],text=True).splitlines()
    sizes[label]={v[3]:int(v[1],16) for line in rows if len(v:=line.split())==4 and v[3]=='PlayerResults'}
memory=read(firmware/'memory.json');before_memory=read(out/'before/memory.json')
assert memory['sram']==before_memory['sram'] and memory['flash']<=61440
result=dict(passed=True,binary_sha256=sha,memory=memory,before_memory=before_memory,
    flash_saved=before_memory['flash']-memory['flash'],routine_sizes=sizes,
    unit=unit,emulator=emulator,optional_builds=configs,tas_sections=tas['tas_sections_byte_identical'],
    assets=verify(blob,firmware),published=False,gameplay_limits_or_rules_changed=False,
    verification_scope='Results-award oracle and real two-player contexts; no fresh gameplay benchmark or full TAS replay.')
(out/'summary.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:v for k,v in result.items() if k not in ['emulator','tas_sections']},indent=2))
