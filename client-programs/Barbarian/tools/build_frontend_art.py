"""Explicitly recompose editable frontend PNGs from original Amiga crops.

No game-stage inputs are touched. Normal ROM builds consume these PNGs as-is,
so later hand edits survive; run this tool only to re-import this composition.
"""
from pathlib import Path
from PIL import Image
import ast,hashlib,json
R=Path(__file__).resolve().parents[1]
source=R/'reference/amiga-assets/menu/titre.png'
original=Image.open(source).convert('RGB')
node=ast.parse((R/'tools/build_menu_font.py').read_text())
patterns=ast.literal_eval(next(n.value for n in node.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='patterns' for t in n.targets)))
def caption(image,text,y,color):
 left=(160-(len(text)*4-1))//2
 for i,ch in enumerate(text):
  for bit,v in enumerate(patterns[ch]):
   if v=='1':image.putpixel((left+i*4+bit%3,y+bit//3),color)
banner=original.crop((44,10,272,70))
title=Image.new('RGB',(160,128))
title.paste(banner.resize((144,36),Image.Resampling.NEAREST),(8,6))
# Matching stone figures frame the useful text without retaining the scores.
for box,xy in (((10,72,108,200),(0,54)),((212,72,310,200),(117,54))):
 title.paste(original.crop(box).resize((43,56),Image.Resampling.NEAREST),xy)
gold=(218,145,72);steel=(128,128,128)
caption(title,'THE ULTIMATE WARRIOR',46,gold)
for x in range(48,112):
 title.putpixel((x,60),gold);title.putpixel((x,112),gold)
# One framed title is also the live mode menu. Labels are drawn in its centre.
menu=title.copy()
inputs=[]
# Frontends have no fighters. Retain their original logo/stone colors instead
# of spending palette entries on gameplay-only greens and opponent tints.
colors=[None]*16
for slot,color in {0:(0,0,0),3:(255,0,0),4:gold,7:(255,255,255)}.items():colors[slot]=color
used=set(c for c in colors if c is not None)
for color in sorted(set(title.getdata())):
 if color in used:continue
 slot=colors.index(None);colors[slot]=color;used.add(color)
colors=[c if c is not None else (0,0,0) for c in colors]
for name,image in (('bg-title',title),('bg-menu',menu)):
 path=R/f'resources/gfx/{name}.png';image.save(path)
 inputs.append(dict(png=path.relative_to(R).as_posix(),sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
 palette=Image.new('RGB',(16,1));palette.putdata(colors)
 palette.save(R/f'resources/palette/{name[3:]}-palette.png')
report=dict(source=source.relative_to(R).as_posix(),source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
 display=[160,128],logo_crop=[44,10,272,70],score_table_removed=True,
 combined_title_menu=True,button_hints=False,menu_header_rows=[6,51],inputs=inputs)
(R/'data/frontend-art.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
