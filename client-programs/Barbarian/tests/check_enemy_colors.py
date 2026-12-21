"""Check original opponent colors and ensure dynamic slots cannot tint scenery."""
from pathlib import Path
from collections import Counter
from PIL import Image
import json,re,hashlib
R=Path(__file__).resolve().parents[1]
records=json.loads((R/'data/enemy-palettes.json').read_text())
words=list(map(int,re.search(r'\{(.*?)\}',(R/'data/enemy-palettes.inc').read_text(),re.S)[1].split(',')))
for row,word in zip(records,words):
 p=R/'reference/amiga-assets'/row['source'];assert hashlib.sha256(p.read_bytes()).hexdigest()==row['sha256']
 colors=Counter(Image.open(p).convert('RGB').getdata())
 assert colors[tuple(row['skin'])]==436
 assert colors[tuple(row['clothing'])]>=113
 dac=lambda c:((c[0]&224)>>5)|((c[1]&224)>>2)|(c[2]&192)
 assert word==dac(row['skin'])|(dac(row['clothing'])<<8)
assert len(set(words))==8
bg=(R/'data/BARB-GFX.DAT').read_bytes()
screens=('arena','forest','menu','plaine','throne','title','boss')
for i,screen in enumerate(screens):
 if screen in ('menu','title'):continue # Static frontend palettes may use all slots.
 assert all(b>>4 not in (6,9) and b&15 not in (6,9) for b in bg[i*13696:(i+1)*13696]),screen
report=dict(passed=True,source_palettes=8,distinct_palettes=8,background_bytes=len(bg),reserved_slots=[6,9])
(R/'build/enemy-colors-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
