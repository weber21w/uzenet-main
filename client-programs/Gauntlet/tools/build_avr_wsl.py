"""Compile the Makefile's current AVR plan with WSL's matching GCC 5.4.

Fallback for Windows toolchain allocation failures; uses existing generated
assets and writes the normal default objects. Does not change emulator files.
"""
from pathlib import Path
import subprocess,shlex,re,sys
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/uzenet-default';OUT.mkdir(exist_ok=True)
prefix='C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-'
# Dependency files are shared with the native Windows make invocation.
for dep in (ROOT/'default').glob('*.d'):
 data=dep.read_text()
 native=re.sub(r'/mnt/([a-z])/',lambda m:m[1].upper()+':/',data)
 if native!=data:dep.write_text(native)
plan=subprocess.check_output(['C:/mingw32/bin/mingw32-make.exe','-Bn','-C',str(ROOT/'default'),'AVR_PREFIX='+prefix,'Gauntlet.elf',*sys.argv[1:]],text=True)
def unix(value):
 return re.sub(r'([A-Za-z]):[/\\]',lambda m:'/mnt/'+m[1].lower()+'/',value).replace('\\','/')
commands=[]
for line in plan.splitlines():
 if 'avr-gcc"' not in line:continue
 args=shlex.split(line);args[0]='avr-gcc';args=[unix(a) for a in args]
 args=[a.replace('../kernel/spiram.S','../kernel/spiram.s') for a in args]
 commands.append(shlex.join(args))
assert commands
commands.extend(['avr-objcopy -O binary -R .eeprom Gauntlet.elf Gauntlet.bin','avr-objcopy -O ihex -R .eeprom Gauntlet.elf Gauntlet.hex','avr-nm -n Gauntlet.elf > Gauntlet.sym'])
script=OUT/'compile-wsl.sh';script.write_text('set -e\ncd '+shlex.quote(unix(str(ROOT/'default')))+'\n'+'\n'.join(commands)+'\n',newline='\n')
with (OUT/'wsl-build.log').open('w') as log:subprocess.run(['wsl.exe','--exec','bash',unix(str(script))],stdout=log,stderr=log,check=True)
for dep in (ROOT/'default').glob('*.d'):
 data=dep.read_text();dep.write_text(re.sub(r'/mnt/([a-z])/',lambda m:m[1].upper()+':/',data))
print(subprocess.check_output(['wsl.exe','--exec','avr-size',unix(str(ROOT/'default/Gauntlet.elf'))],text=True))
