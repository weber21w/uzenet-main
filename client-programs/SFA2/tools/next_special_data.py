"""Read compact source records; no runtime approximations live in this module."""
import json,struct
from pathlib import Path
R=Path(__file__).resolve().parents[1]
def word(b,p):return int.from_bytes(b[p:p+2],'little')
def load(folder):
 folder=Path(folder);plan=json.loads((folder/'plan.json').read_text());groups=[[] for _ in plan]
 raw=(folder/'compact-steps.bin').read_bytes();assert len(raw)%562==0
 period=plan[0].get('period',720)
 for n in range(0,len(raw),562):
  t=struct.unpack_from('<I',raw,n)[0];i=(t-2400)//period
  if 0<=i<len(groups):groups[i].append(dict(t=t,a=raw[n+4:n+260],b=raw[n+260:n+516],desc=raw[n+516:n+532],attack=raw[n+532:n+560],pause=raw[n+560],active=raw[n+561]))
 return [dict(c,rows=rows,folder=str(folder.relative_to(R)),initial=(folder/'initial.wram').read_bytes()) for c,rows in zip(plan,groups)]
def special_rows(case):
 state=16 if case['super'] else 14
 return [r for r in case['rows'] if r['active'] and r['a'][5]==0 and r['a'][6]==state]
