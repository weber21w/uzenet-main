"""Live text/variable features; no tick, replay position or RNG features."""
import re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
text=(ROOT/'data/generated/font/mecc_font.inc').read_text()
ADVANCE=[int(x,16) for x in re.findall(r'0x([0-9a-f]+)',text.split('mecc_font_advance[96] PROGMEM = {')[1].split('};')[0])]
FEATURES=['base','variables','records','variables_records','records_squared','has_records','header_chars','all_chars','variables_chars','wrapped_lines']+[f'ascii{c}_phase{p}' for c in range(32,128) for p in range(7)]
def features(e):
 b=e['before'];s=b['scalars'];z=int(s['Z']);v=e['variables']
 texts=[s['A$']+s['Z$']]+['   '+t for t in b['arrays'].get('T$',{}).get('values',[])[:z]]
 size=sum(map(len,texts));out=[1,v,z,z*v,z*z,int(z!=0),len(texts[0]),size,size*v,0]+[0]*(96*7)
 for t in texts:
  x=36
  for ch in t:
   c=ord(ch)-32
   if x+ADVANCE[c]>223:x=36;out[9]+=1
   out[10+7*c+x%7]+=1;x+=ADVANCE[c]+2
 return out
