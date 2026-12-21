"""Trace pose-specific muscle creases into persistent, palette-limited PNGs.

Preview by default; --apply writes the inspected versions. Flat references and
an exact point manifest keep changes reversible and auditable. No runtime cost.
"""
from pathlib import Path
from PIL import Image,ImageDraw
import argparse,json,hashlib,shutil
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--apply',action='store_true');a=p.parse_args()
cfg=json.loads((R/'resources/fighter-details.json').read_text())
out=R/'build/fighter-details';out.mkdir(exist_ok=True)
flat=R/'reference/flat-fighters';flat.mkdir(exist_ok=True)
skin=(255,182,145,255);ink=(0,0,0,255)
reports={}
for name,anchors in cfg['stroke_anchors'].items():
    path=R/f'resources/gfx/{name}.png';base=flat/(name+'.png')
    if not base.exists():shutil.copyfile(path,base)
    original=Image.open(base).convert('RGBA');candidate=original.copy()
    left,top,right,bottom=cfg['protected_faces'][name]
    def allowed(x,y):
        return (0<=x<original.width and 0<=y<original.height and
                not(left<=x<right and top<=y<bottom) and original.getpixel((x,y))==skin)
    strokes=[]
    for stroke in anchors:
        options=[]
        for length in range(len(stroke),1,-1):
            for dy in range(-2,3):
                for dx in range(-2,3):
                    points=[(x+dx,y+dy) for x,y in stroke[:length]]
                    if not all(allowed(x,y) for x,y in points):continue
                    score=(len(stroke)-length)*100+abs(dx)+abs(dy)
                    options.append((score,abs(dx),abs(dy),points))
        if not options:continue
        points=min(options)[-1];strokes.append(points)
        for point in points:candidate.putpixel(point,ink)
    changed=[(x,y) for y in range(original.height) for x in range(original.width)
             if original.getpixel((x,y))!=candidate.getpixel((x,y))]
    assert len(changed)>=2,(name,'No useful body creases')
    assert all(allowed(x,y) and candidate.getpixel((x,y))==ink for x,y in changed)
    assert set(candidate.getdata())<=set(original.getdata()),name
    candidate.save(out/(name+'.png'))
    if a.apply:candidate.save(path)
    reports[name]=dict(points=changed,strokes=strokes,face=list(cfg['protected_faces'][name]),
                      original_sha256=hashlib.sha256(base.read_bytes()).hexdigest(),
                      pixels=len(changed),size=list(original.size))
names=list(reports);board=Image.new('RGB',(1000,((len(names)+9)//10)*190),'#202632');d=ImageDraw.Draw(board)
for i,name in enumerate(names):
    image=Image.open(out/(name+'.png')).convert('RGB');x=(i%10)*100;y=(i//10)*190
    board.paste(image.resize((image.width*2,image.height*2),Image.Resampling.NEAREST),(x,y+20))
    d.text((x,y),name,fill='white')
board.save(out/'all-poses.png')
report=dict(applied=a.apply,poses=len(reports),pixels=sum(r['pixels'] for r in reports.values()),
            shade='existing black ink',silhouettes_unchanged=True,palette_unchanged=True,frames=reports)
(out/'details.json').write_text(json.dumps(report,indent=2)+'\n')
if a.apply:(R/'data/fighter-details.json').write_text(json.dumps(report,indent=2)+'\n')
print({k:v for k,v in report.items() if k!='frames'})
