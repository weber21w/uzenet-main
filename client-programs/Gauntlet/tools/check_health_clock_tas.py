"""Retain exact TAS clock, demon aiming, movement and scheduler sections."""
import json,shlex,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/health-clock'
prefix=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
args=shlex.split(next(x for x in (out/'build.log').read_text().splitlines() if ' -c ../monsters.c ' in x))
args=[x.replace('-DGAUNTLET_TAS_COMPAT=0','-DGAUNTLET_TAS_COMPAT=1').replace('-DGAUNTLET_PASSWORDS=0','-DGAUNTLET_PASSWORDS=1').replace('-DGAUNTLET_BL5=1','-DGAUNTLET_BL5=0') for x in args]
objects=[]
for label,source in [('before',out/'before/monsters.c'),('after',root/'monsters.c')]:
    command=args[:];command[command.index('-c')+1]=str(source)
    obj=out/('monsters-tas-'+label+'.o');command[command.index('-o')+1]=str(obj)
    subprocess.run(command,cwd=root/'default',check=True,capture_output=True);objects.append(obj)
sizes={}
for name in ('HealthTick','DemonFire','Move','MonstersTick','FireballsTick'):
    contents=[]
    for label,obj in zip(('before','after'),objects):
        target=out/(name+'-tas-'+label+'.bin')
        subprocess.run([str(prefix/'avr-objcopy.exe'),'-O','binary','-j','.text.'+name,str(obj),str(target)],check=True)
        contents.append(target.read_bytes())
    assert contents[0] and contents[0]==contents[1],name;sizes[name]=len(contents[0])
result=dict(passed=True,tas_sections_byte_identical=sizes)
(out/'tas-proof.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
