"""Recover retained US dialogue scripts and capture their original PPU artwork.

The fixture forces the original rival/final-dialogue entry path; text, speaker
order, text animation and 300-field page holds run in the original engine.
Stage layers are hidden and backdrop color 0 is magenta for an alpha mask.
"""
import concurrent.futures,hashlib,json,os,struct,subprocess
from pathlib import Path
from PIL import Image
import numpy as np
R=Path(__file__).resolve().parents[1];ROM=R/'assets/Street Fighter Alpha 2 (USA).sfc';b=ROM.read_bytes()
NAMES=['ryu','ken','akuma','charlie','chun-li','adon','sodom','guy','birdie','rose','m-bison','sagat','dan','sakura','rolento','dhalsim','zangief','gen']
OMITTED={'gen','rose','sodom','rolento'}
GLYPHS={0:' ',0x3f:'/',0x40:'"',0x41:'"',0x42:'-',0x43:'?',0x44:'!',0x45:',',0x46:'.',0x47:"'",0xfe:'\n'}
GLYPHS.update({i+1:str(i) for i in range(10)})
GLYPHS.update({i+0xb:chr(i+65) for i in range(26)})
GLYPHS.update({i+0x25:chr(i+97) for i in range(26)})

def scripts():
 result=[]
 for phase in (0,1):
  speakers=struct.unpack_from('<H',b,0x17c2+phase*2)[0];texts=struct.unpack_from('<H',b,0x1944+phase*2)[0]
  for player,name in enumerate(NAMES):
   if name in OMITTED:continue
   script=struct.unpack_from('<H',b,speakers+player*2)[0];order=list(b[script:script+4]);active=[v for v in order if v!=255]
   if any(NAMES[v] in OMITTED for v in active):continue
   peer=next(v for v in active if v!=player);address=0x120000+struct.unpack_from('<H',b,texts+player*2)[0];pages=[]
   for speaker in active:
    end=b.index(255,address);raw=b[address:end];assert all(v in GLYPHS for v in raw)
    pages.append(dict(speaker=NAMES[speaker],rom_offset=address,encoded_hex=raw.hex(),text=''.join(GLYPHS[v] for v in raw)));address=end+1
   result.append(dict(player=name,original_id=player,phase=phase,opponent=NAMES[peer],original_opponent_id=peer,speaker_table=script,pages=pages))
 return result

def capture(case):
 name=f"{case['player']}-{case['phase']}";out=R/'build/dialogue/captures'/name;out.mkdir(parents=True,exist_ok=True)
 with (out/'capture.log').open('w') as log:
  subprocess.run([str(R/'build/dialogue/capture-dialogue'),str(ROM),str(out),str(case['original_id']),str(case['phase']),str(case['original_opponent_id'])],env=dict(os.environ,SFA2_DIALOGUE_MASK='1'),stdout=log,stderr=log,check=True)
 dest=R/'assets/resources/graphics/dialogue';dest.mkdir(exist_ok=True)
 for n,page in enumerate(case['pages']):
  source=out/f'page-{n}.ppm';a=np.array(Image.open(source).convert('RGB'));alpha=np.where((a[:,:,0]==a[:,:,2])&(a[:,:,0]!=0)&(a[:,:,1]==0),0,255).astype('uint8')
  assert np.any(alpha==0) and np.count_nonzero(alpha)>1000,'Missing original text/portrait alpha mask'
  target=dest/f'{name}-{n}.png';Image.fromarray(np.dstack([a,alpha])).save(target)
  page.update(art=target.relative_to(R).as_posix(),source_ppm_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),art_sha256=hashlib.sha256(target.read_bytes()).hexdigest())
 return case

if __name__=='__main__':
 cases=scripts()
 with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
  cases=list(pool.map(capture,cases))
 report=dict(source_rom_sha256=hashlib.sha256(b).hexdigest(),page_hold_fields=300,advance='New B/Y/A/X face-button press; original C0:1794-17AA',text_encoding=GLYPHS,scripts=cases,omitted=sorted(OMITTED),trigger_evidence=['C0:2D8B-2DBB rival-entry flag $1B68 selects phase 0','C0:2DE8-2E57 final stage index 7 selects phase 1','C0:2D80-2D88 and 2E0D-2E15 exclude two-player/demo playback'],capture_scope='Original presentation entry forced for extraction. Foreground is original PPU output; stage layers suppressed only to recover transparency.')
 (R/'assets/resources/combat/dialogue.json').write_text(json.dumps(report,indent=2)+'\n');print(f"Captured {len(cases)} original exchanges / {sum(len(v['pages']) for v in cases)} pages.")
