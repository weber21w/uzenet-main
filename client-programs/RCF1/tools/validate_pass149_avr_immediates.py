from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
files=list((root/'videoModeRcProAm').glob('*.s')) + list((root/'scanlineMixer').glob('*.s')) + list((root/'audio').glob('*.s'))
# AVR immediate forms below require registers r16..r31.
pat=re.compile(r'(?im)^\s*(ldi|andi|ori|subi|sbci|cpi)\s+r(\d+)\s*,')
bad=[]
for path in files:
    for n,line in enumerate(path.read_text(errors='ignore').splitlines(),1):
        m=pat.search(line)
        if m and int(m.group(2)) < 16:
            bad.append((path.relative_to(root),n,line.strip()))
if bad:
    for p,n,l in bad:
        print(f'FAIL {p}:{n}: {l}')
    sys.exit(1)
print(f'PASS AVR immediate-register legality across {len(files)} assembly sources')
