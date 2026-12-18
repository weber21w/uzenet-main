"""Recolor native paired fatality captures before shared-palette quantization."""
import json,subprocess,sys
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from pack_fatal_pair import pack_pair
R=Path(__file__).resolve().parents[1]
jobs=[]
# IDs 56..71: Reptile's spine rip and flame, against seven originals and Reptile.
for style,source in enumerate((2,6)):
 for victim in range(8):jobs.append((f'reptile-{style}-{victim}',f'{source}-{victim if victim<7 else 6}',(0,1) if victim==7 else (0,),False))
# IDs 72..78: original winners against Reptile. ID 79: Reptile's Pit fall.
for winner in range(7):jobs.append((f'victim-reptile-{winner}',f'{winner}-6',(1,),False))
jobs.append(('pit-reptile','pit-6',(1,),True))
def capture(job):
 tag,source,reptile,pit=job;folder=R/f'build/fatal-pair-{tag}'
 if (folder/'clip.json').exists():return
 meta=json.loads((R/f'build/fatal-pair-{source}/capture.json').read_text())
 ip=folder.with_name(folder.name+'-inputs.json');pp=folder.with_name(folder.name+'-patches.json')
 ip.write_text(json.dumps(meta['inputs']));pp.write_text(json.dumps(meta['patches']))
 subprocess.run([sys.executable,str(R/'tools/capture_reference.py'),'--start',str(meta['start']),'--end',str(meta['end']),'--every','4','--output',folder.name,'--inputs',str(ip),'--patches',str(pp),'--vdp'],check=True,cwd=R,stdout=subprocess.DEVNULL)
 pack_pair(folder,pit=pit,reptile=reptile)
with ThreadPoolExecutor(max_workers=3) as pool:list(pool.map(capture,jobs))
