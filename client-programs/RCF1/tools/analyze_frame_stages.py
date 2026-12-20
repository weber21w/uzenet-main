"""Separate foreground work from IRQ time on normal and missed updates."""
from pathlib import Path
import json,statistics,sys
p=Path(sys.argv[1]);events=json.loads(p.read_text());frames=[];current=None
names=['camera/HUD','sprite prepare','input/network','AI + physics','contact/progress/results','audio events','camera/effects']
for e in events:
 if e['value']==1:
  if current and all(i in current for i in range(1,9)):
   a,b=current[1],current[8]
   item=dict(start=a['abs_cycle'],wall=b['abs_cycle']-a['abs_cycle'],work=(b['fg_cycle']-a['fg_cycle'])&0xffffffff,
    interval=e['abs_cycle']-a['abs_cycle'],idle=(e['fg_cycle']-b['fg_cycle'])&0xffffffff,
    stages={name:(current[i+2]['fg_cycle']-current[i+1]['fg_cycle'])&0xffffffff for i,name in enumerate(names)})
   item['missed']=item['interval']>476840*1.5
   spans={'sprite claim':(2,20),'sprite backgrounds':(20,21),'sprite blit':(21,22),'sprite commit':(22,3),'contact + progress':(5,31),'results':(31,6)}
   for car in range(4):
    spans[f'car {car} steering']=(40+car,50+car)
    spans[f'car {car} physics']=(50+car,60+car)
   item['detail']={name:(current[b]['fg_cycle']-current[a]['fg_cycle'])&0xffffffff for name,(a,b) in spans.items() if a in current and b in current}
   frames.append(item)
  current={1:e}
 elif current:current[e['value']]=e
def summary(group):
 out={}
 for key in ('work','wall','interval','idle'):
  vals=sorted(v[key] for v in group);out[key]=dict(mean=round(statistics.mean(vals)),p99=vals[min(len(vals)-1,int(len(vals)*.99))],max=max(vals))
 out['stages']={name:dict(mean=round(statistics.mean(v['stages'][name] for v in group)),max=max(v['stages'][name] for v in group)) for name in names}
 detail=set().union(*(v['detail'] for v in group))
 out['detail']={name:dict(mean=round(statistics.mean(vals)),max=max(vals)) for name in sorted(detail) if (vals:=[v['detail'][name] for v in group if name in v['detail']])}
 return dict(count=len(group),**out)
assert frames
report=dict(updates=len(frames),all=summary(frames),groups={str(m):summary(g) for m in (False,True) if (g:=[v for v in frames if v['missed']==m])},longest=sorted(frames,key=lambda v:-v['work'])[:10])
p.with_name('stage-summary.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='longest'},indent=2))
