"""Exhaust page-crossing identities used by the source-timed SID sequencer."""
from pathlib import Path
import json
for high in (0,1,0x9f,255):
 for low in range(256):
  base=high*256+low
  for index in range(256):
   old=int(bool((base^((base+index)&65535))&0xff00))
   assert old==(low+index)>>8
  for last in (2,10,11):
   expected=sum(bool((base^((base+i)&65535))&0xff00) for i in range(last+1))
   assert expected==max(0,low-(255-last))
for command in range(0xf0,0xfa):
 assert sum(6+2+4+2 for j in range(9,command-0xf0,-1))==(0xf9-command)*14
report=dict(passed=True,page_cases=4*256*256,span_cases=4*256*3,dispatch_cases=10)
(Path(__file__).resolve().parents[1]/'build/vsync-audio/page-costs.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
