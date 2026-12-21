"""Recompose only the seated figure through the existing source-art pipeline."""
from pathlib import Path
import hashlib,json,shutil
from PIL import Image
from stage_details import seated_woman,WOMAN_BOX
R=Path(__file__).resolve().parents[1]
out=R/'build/throne-woman-smaller';out.mkdir(exist_ok=True)
assert not (out/'changes.json').exists(),'Already applied; preserve the original input snapshot'
art,_=seated_woman(R/'reference/amiga-assets')
def overlay(box):
 left,top,right,bottom=box
 source=Image.new('RGBA',(320,200));figure=art.resize((right-left,bottom-top),Image.Resampling.NEAREST)
 source.paste(figure,(left,top))
 view=Image.new('RGBA',(160,128))
 view.putdata([source.getpixel((40+x*3//2,y+72)) for y in range(128) for x in range(160)])
 return view
old=overlay((188,106,244,148));new=overlay(WOMAN_BOX)
source=Image.open(R/'reference/amiga-assets/stage/trone.gif').convert('RGB')
rows=[]
for name,offset in [('bg-throne.png',0),('panorama-throne.png',26)]:
 p=R/'resources/gfx'/name;shutil.copyfile(p,out/name)
 image=Image.open(p).convert('RGB');before=image.copy()
 for y in range(128):
  for x in range(160):
   if old.getpixel((x,y))[3]:image.putpixel((x+offset,y),source.getpixel((40+x*3//2,y+72)))
   pixel=new.getpixel((x,y))
   if pixel[3]:image.putpixel((x+offset,y),pixel[:3])
 image.save(p)
 rows.append(dict(png=p.relative_to(R).as_posix(),before_sha256=hashlib.sha256((out/name).read_bytes()).hexdigest(),
  after_sha256=hashlib.sha256(p.read_bytes()).hexdigest(),changed_pixels=sum(a!=b for a,b in zip(before.getdata(),image.getdata()))))
(out/'changes.json').write_text(json.dumps(dict(source_box_before=[188,106,244,148],source_box_after=list(WOMAN_BOX),
 horizontal_scale=50/56,vertical_scale=38/42,approximately_three_display_pixels_left=True,feet_level_preserved=True,images=rows),indent=2)+'\n')
print(json.dumps(rows))
