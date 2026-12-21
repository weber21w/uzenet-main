"""Preserve the eight original opponent palettes without duplicating poses."""
from pathlib import Path
from collections import Counter
import hashlib,json,shutil
from PIL import Image
R=Path(__file__).resolve().parents[1]
source=Path('C:/Users/lwebe/Desktop/barbarians/barbarianAMIGA/AMIGA')
records=[];words=[]
for level in range(8):
 rel=Path(f'spritesB/spritesB{level}/debout.gif');p=R/'reference/amiga-assets'/rel
 if not p.exists():p.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(source/rel,p)
 colors=Counter(Image.open(p).convert('RGB').getdata())
 opaque=[c for c,n in colors.most_common() if c not in ((255,255,255),(0,0,0))]
 skin=opaque[0];cloth=opaque[1] if len(opaque)>1 else (0,0,0)
 dac=lambda c:((c[0]&224)>>5)|((c[1]&224)>>2)|(c[2]&192)
 words.append(dac(skin)|(dac(cloth)<<8))
 records.append(dict(level=level,source=rel.as_posix(),sha256=hashlib.sha256(p.read_bytes()).hexdigest(),skin=skin,clothing=cloth,dac=[dac(skin),dac(cloth)]))
(R/'data/enemy-palettes.inc').write_text('/* Original spritesB0..7 skin and clothing DAC values. */\nstatic const u16 barbEnemyPalettes[8] PROGMEM={'+','.join(str(w) for w in words)+'};\n')
(R/'data/enemy-palettes.json').write_text(json.dumps(records,indent=2)+'\n')
