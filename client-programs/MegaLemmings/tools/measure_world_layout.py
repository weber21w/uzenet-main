#!/usr/bin/env python3
"""Link the same objects without early worker packing into a diagnostic ELF.

Run in WSL with the AVR GCC 7.3 toolchain on PATH. Production artifacts are
read-only; no ROM is rebuilt. This measures flash usage, not execution timing.
"""
import hashlib,json,re,shlex,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'default/prediction-validation'
rom=root/'default/MEGALEMM.uze';before=hashlib.sha256(rom.read_bytes()).hexdigest()
line=next(x for x in (out/'build.log').read_text().splitlines() if x.startswith('avr-gcc -mmcu=') and ' -o MEGALEMM.elf' in x)
args=shlex.split(line);args.remove('obj/world_early.o')
args.insert(args.index('obj/world_critical.o')+1,'obj/world_early.o')
args[args.index('-o')+1]='prediction-validation/layout-unpacked.elf'
args=[x.replace('-Wl,-Map=MEGALEMM.map','-Wl,-Map=prediction-validation/layout-unpacked.map') for x in args]
subprocess.run(args,cwd=root/'default',check=True,capture_output=True,text=True)
def flash(p):
    t=subprocess.check_output(['avr-size','-A',str(p)],text=True)
    return sum(int(n) for _,n in re.findall(r'^(\.text|\.data)\s+(\d+)',t,re.M))
packed=flash(root/'default/MEGALEMM.elf');unpacked=flash(out/'layout-unpacked.elf')
assert hashlib.sha256(rom.read_bytes()).hexdigest()==before
report=dict(passed=True,same_object_files=True,production_flash=packed,
    unpacked_flash=unpacked,flash_bytes_recovered=unpacked-packed,rom_sha256=before)
(out/'layout-comparison.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
