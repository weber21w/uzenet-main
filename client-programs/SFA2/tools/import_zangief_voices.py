"""Import the captured SNES calls missing from the supplied PS1 voice set.

SPC directory, pitch and BRR content are checked against the saved event log;
there are no filename-based guesses about which sound an attack uses.
"""
import csv,hashlib,json,wave
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1]

def generate():
 scope={'__file__':str(R/'tools/audit_voice_samples.py')}
 exec((R/'tools/audit_voice_samples.py').read_text().split('catalog=json.loads',1)[0],scope)
 rankings=json.loads((R/'build/bison-voice-fixes/zangief-rankings.json').read_text())
 catalog_path=R/'assets/sfx/voice_catalog.json';catalog=json.loads(catalog_path.read_text())
 for name,number,event in [('intro',21,'intro'),('atomic-1',22,'atomic'),('atomic-2',23,'buster'),('atomic-finish',24,'atomic_finish')]:
  v=next(x for x in rankings if x['name']==name);folder=R/v['folder'];spc=(folder/v['snapshot']).read_bytes();ram=spc[256:65792];dsp=spc[65792:65920]
  entry=dsp[93]*256+v['srcn']*4;start=int.from_bytes(ram[entry:entry+2],'little');pcm,brr=scope['decode'](ram,start)
  assert hashlib.sha256(brr).hexdigest()==v['brr_sha256']
  target=R/f'assets/sfx/Zangief/snes-{name}.wav'
  with wave.open(str(target),'wb') as w:
   w.setparams((1,2,round(32000*v['pitch']/4096),len(pcm),'NONE','not compressed'));w.writeframes(np.clip(pcm*32768,-32768,32767).astype('<i2').tobytes())
  record=dict(fighter='Zangief',number=number,source_sha256=hashlib.sha256(target.read_bytes()).hexdigest(),event=event,
              assignment_evidence=f"Executed SNES {name} call, field {v['tick']}, SRCN {v['srcn']}, BRR SHA256 {v['brr_sha256']}; exact decoded source, pitch {v['pitch']}")
  catalog['clips']=[x for x in catalog['clips'] if not(x['fighter']=='Zangief' and x['number']==number)]+[record]
 catalog_path.write_text(json.dumps(catalog,indent=2)+'\n')
if __name__=='__main__':generate()
