"""Pack the original attract-mode controller recording into run lengths."""
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
rows=[json.loads(line) for line in (ROOT/'build/attract/inputs.jsonl').read_text().splitlines()]
assert rows and all(row['level']==100 and row['hero']==3 for row in rows)
groups=[]
for row in rows:
    value=row['input']
    if groups and groups[-1][1]==value and groups[-1][0]<255:groups[-1][0]+=1
    else:groups.append([1,value])
data=bytes(value for group in groups for value in group)+b'\0\0'
assert len(data)<=3072
(ROOT/'default/DEMO.DAT').write_bytes(data)
print(f'{len(rows)} attract updates, {len(data)} bytes')
