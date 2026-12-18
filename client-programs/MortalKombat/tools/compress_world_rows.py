"""Losslessly compress repeated stage row rules into ordered runs."""
import json,re
from pathlib import Path
O=Path(__file__).resolve().parents[1]/'build/actors'
s=(O/'scroll_assets.h').read_text();rows=json.loads(s[s.index('={')+1:s.rindex(';')].replace('{','[').replace('}',']'))
flat=[];offsets=[]
for row in rows:
 offsets.append(len(flat));start=0;decoded=[]
 while start<len(row):
  end=start+1
  while end<len(row) and row[end]==row[start]:end+=1
  flat.append([end,row[start]]);decoded.extend([row[start]]*(end-start));start=end
 assert decoded==row
assert all(((v&15) if v>>8==1 else (v>>4)&15)<=4 for row in rows for v in row), 'retained viewport exceeds 96-pixel margin'
assert len(flat)<256 and all(len(row)==128 for row in rows)
h='typedef struct __attribute__((packed)){u8 end;u16 info;} MkWorldRun;\n'
h+='static const u8 mk_world_run_offsets[7] PROGMEM={'+','.join(map(str,offsets))+'};\n'
h+='static const MkWorldRun mk_world_runs[] PROGMEM={'+','.join('{%d,%d}'%tuple(r) for r in flat)+'};\n'
(O/'scroll_runs.h').write_text(h)
(O/'scroll-runs.json').write_text(json.dumps(dict(rows=896,runs=len(flat),raw_bytes=1792,encoded_bytes=7+len(flat)*3,lossless=True),indent=2))
print('world row rules',1792,'->',7+len(flat)*3,'bytes')
