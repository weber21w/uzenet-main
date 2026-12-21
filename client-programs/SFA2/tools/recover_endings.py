"""Capture original ending still pages, text pointers and music for retained fighters."""
import concurrent.futures,subprocess,json,hashlib,wave
from pathlib import Path
from PIL import Image
R=Path(__file__).resolve().parents[1]
NAMES=['ryu','ken','akuma','charlie','chun-li','adon','sodom','guy','birdie','rose','m-bison','sagat','dan','sakura','rolento','dhalsim','zangief','gen']
OMITTED={'gen','rose','sodom','rolento'}
def capture(item):
 i,name=item;o=R/'build/endings'/name;o.mkdir(exist_ok=True)
 with (o/'log').open('a') as log:
  if not (o/'pages.csv').exists():subprocess.run([str(R/'build/endings/capture'),str(R/'assets/Street Fighter Alpha 2 (USA).sfc'),str(o),str(i),'20000'],stdout=log,stderr=log,check=True)
 g={int(k):v for k,v in json.loads((R/'assets/resources/combat/dialogue.json').read_text())['text_encoding'].items()};g[0x4a]="'";pages=[]
 target=R/'assets/resources/graphics/endings';target.mkdir(exist_ok=True)
 for line in (o/'pages.csv').read_text().splitlines():
  n,t,ptr,data=line.split(',');raw=bytes.fromhex(data);text=''.join(g[v] for v in raw);source=o/f'page-{int(n):03}.ppm';dest=target/f'{name}-{len(pages):02}.png';Image.open(source).save(dest)
  pages.append(dict(text=text,encoded_hex=data,rom_pointer=ptr,capture_field=int(t)+30,art=str(dest.relative_to(R)),art_sha256=hashlib.sha256(dest.read_bytes()).hexdigest()))
 assert pages,name
 audio=R/f'assets/resources/audio/ending-{name}.wav'
 with wave.open(str(audio),'wb') as f:f.setnchannels(2);f.setsampwidth(2);f.setframerate(32040);f.writeframes((o/'audio.s16le').read_bytes())
 print(name,len(pages),flush=True)
 return dict(player=name,original_id=i,pages=pages,music=str(audio.relative_to(R)))
if __name__=='__main__':
 with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:cases=list(pool.map(capture,[(i,n) for i,n in enumerate(NAMES) if n not in OMITTED]))
 (R/'assets/resources/combat/endings.json').write_text(json.dumps(dict(source_rom_sha256=hashlib.sha256((R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()).hexdigest(),entry='Original C0:361D-3646 selects campaign ending state C9=0A; D2:CB27 dispatches the retained fighter ending.',text='DA:EED3 source text pointer $1494-$1496, original character encoding.',presentation='Original still frames captured 30 fields after each text block, with native-resolution retypeset text.',omitted=sorted(OMITTED),scripts=cases),indent=2)+'\n')
