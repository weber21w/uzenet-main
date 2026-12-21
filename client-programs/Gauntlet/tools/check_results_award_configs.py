"""Optional password builds retain the C results routine; no duplicate ASM."""
import json,shlex,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/results-award-asm'
prefix=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
lines=(out/'build.log').read_text().splitlines()
args=shlex.split(next(s for s in lines if ' -c ../monsters.c ' in s))
args=[x.replace('-DGAUNTLET_PASSWORDS=0','-DGAUNTLET_PASSWORDS=1') for x in args]
blobs=[]
for label,source in [('before',out/'before/monsters.c'),('after',root/'monsters.c')]:
    command=args[:];command[command.index('-c')+1]=str(source)
    obj=out/('passwords-'+label+'.o');command[command.index('-o')+1]=str(obj)
    p=subprocess.run(command,cwd=root/'default',text=True,capture_output=True)
    (out/('passwords-'+label+'.log')).write_text(p.stdout+p.stderr);p.check_returncode()
    path=out/('passwords-'+label+'.bin')
    subprocess.run([str(prefix/'avr-objcopy.exe'),'-O','binary','-j','.text.PlayerResults',str(obj),str(path)],check=True)
    blobs.append(path.read_bytes())
assert blobs[0] and blobs[0]==blobs[1]
for tas,passwords in [(0,1),(1,0),(1,1)]:
    obj=out/f'disabled-{tas}-{passwords}.o'
    subprocess.run([str(prefix/'avr-gcc.exe'),'-mmcu=atmega644',f'-DGAUNTLET_TAS_COMPAT={tas}',
        f'-DGAUNTLET_PASSWORDS={passwords}','-c',str(root/'results-award.S'),'-o',str(obj)],check=True)
    assert 'PlayerResults' not in subprocess.check_output([str(prefix/'avr-nm.exe'),str(obj)],text=True)
r=dict(passed=True,password_c_section_bytes_identical=len(blobs[0]),assembly_disabled_for_optional_builds=True)
(out/'configs.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
