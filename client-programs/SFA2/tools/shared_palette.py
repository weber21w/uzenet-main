"""Choose native RGB332 colors from the enabled roster and its stage artwork.

No asset exports run on import. Each fighter and stage gets equal weight;
normal costumes get twice the weight of alternate costumes. Optimize the
same RGB distance used by the pixel encoder, directly over the DAC gamut.
"""
import json, os
from pathlib import Path
import numpy as np
from PIL import Image
from fighter_colors import alternate
from game_resources import image as resource_image

def rgb(values):
 a=np.asarray(values,dtype=np.int32)
 return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1)

def histogram(images):
 counts=np.zeros(32768,dtype=np.float64)
 for image,weight in images:
  a=np.asarray(image.convert('RGBA'));p=a[:,:,:3][a[:,:,3]>0].astype(np.int32)
  if not len(p):continue
  p=(p*31+127)//255
  h=np.bincount(p[:,0]*1024+p[:,1]*32+p[:,2],minlength=32768)
  counts+=weight*h/h.sum()
 return counts/counts.sum()

def samples(root):
 roster=json.loads((root/'assets/fighters.json').read_text());groups=[]
 for i,f in enumerate(roster):
  if os.environ.get('SFA2_FULL_ROSTER','0')!='1' and i in (14,16,17):continue
  name=f.get('key',f['name'].lower());folder=root/f'assets/resources/fighters/{name}'
  poses=json.loads((folder/'poses.json').read_text())
  # Evenly sample the pose library, avoiding a walk-cycle or long-move bias.
  ids=np.linspace(0,len(poses)-1,min(48,len(poses)),dtype=int)
  images=[]
  for n in ids:
   im=Image.open(folder/f"pose-{poses[n]['id']:03}.png").convert('RGBA')
   images.extend(((im,2),(alternate(im,i),1)))
  groups.append((name+' fighter',histogram(images),2.0))
  stage=resource_image(f'stages/{name}.png')
  groups.append((name+' stage',histogram([(stage,1)]),1.0))
 return groups

def optimize(root,out,old):
 groups=samples(root);weight=sum(h*w for _,h,w in groups)
 used=np.flatnonzero(weight);p=np.stack((used//1024,(used//32)%32,used%32),axis=-1)*255//31
 distance=((p[:,None,:]-rgb(np.arange(256))[None,:,:])**2).sum(axis=2)
 selected=[0,7,255] # black, red and white are mandatory HUD colors.
 best=distance[:,selected].min(axis=1)
 while len(selected)<14:
  costs=(np.minimum(best[:,None],distance)*weight[used,None]).sum(axis=0)
  costs[selected]=np.inf;selected.append(int(np.argmin(costs)))
  best=np.minimum(best,distance[:,selected[-1]])
 # Coordinate descent, retaining the three mandatory colors.
 for _ in range(12):
  changed=False
  for n in range(3,14):
   others=selected[:n]+selected[n+1:];best=distance[:,others].min(axis=1)
   costs=(np.minimum(best[:,None],distance)*weight[used,None]).sum(axis=0)
   costs[others]=np.inf;candidate=int(np.argmin(costs))
   changed|=candidate!=selected[n];selected[n]=candidate
  if not changed:break
 selected.sort();before=distance[:,np.asarray(old,dtype=int)].min(axis=1);after=distance[:,selected].min(axis=1)
 report={'colors':selected,'old_colors':list(map(int,old)),'reserved':[0,7,255],
         'method':'Balanced enabled roster, normal/alternate poses and all stages; native RGB332 greedy selection and coordinate descent',
         'weighted_error_before':float(before@weight[used]/weight.sum()),
         'weighted_error_after':float(after@weight[used]/weight.sum()),
         'groups':[dict(name=name,before=float(before@h[used]),after=float(after@h[used])) for name,h,_ in groups]}
 out.mkdir(parents=True,exist_ok=True);(out/'palette-analysis.json').write_text(json.dumps(report,indent=2))
 assert report['weighted_error_after']<report['weighted_error_before']
 return np.array(selected,dtype=np.uint8)

if __name__=='__main__':
 root=Path(__file__).resolve().parents[1];out=root/'build/palette-study'
 meta=json.loads((root/'build/audio-fifo/assets.json').read_text())
 print(optimize(root,out,meta['palettes'][1:15]))
 print((out/'palette-analysis.json').read_text())
