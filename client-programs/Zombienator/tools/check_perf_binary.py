from pathlib import Path
import subprocess
subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom','build/PERF.elf','build/perf-check.bin'],check=True)
a=Path('build/perf-check.bin').read_bytes();b=Path('build/PERF.UZE').read_bytes()[512:]
print(len(a),len(b),a==b[:len(a)])
print(a[0xbf28:0xbf38].hex(),b[0xbf28:0xbf38].hex())
print(next(((i,x,y) for i,(x,y) in enumerate(zip(a,b)) if x!=y),None))
