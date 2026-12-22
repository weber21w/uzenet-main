"""Offline per-letter SNES texture transfer onto the existing 96x32 logo."""
from pathlib import Path
from PIL import Image
import sys,json
from mode13_palette import MODE13_PALETTE_RGB888 as PAL
ROOT=Path(__file__).resolve().parents[1]
import json
from analyze_snes_reference import near
report=json.loads((ROOT/'default/native/snes-reference/color-study.json').read_text())
palette=list(PAL)
for k,v in report['title']['palette_slots'].items():palette[int(k)]=tuple(v)
slots=[i for i in range(15) if i!=6]
colors=[palette[i] for i in slots]
source=Image.open(ROOT/'default/native/snes-reference/joust-title.png').convert('RGB')
from emit_joust_title import extract
original=extract();old=Image.new('RGB',(96,32));old.putdata([PAL[(0,11,3)[original[32+y*80//32][11+x*138//96]]] for y in range(32) for x in range(96)])
# Isolate the original gold-letter connected components, preserving every edge.
mask={(x,y) for y in range(32) for x in range(96) if old.getpixel((x,y))==PAL[3]};components=[]
while mask:
 seed=mask.pop();q=[seed];part=[seed]
 while q:
  x,y=q.pop()
  for dx,dy in [(1,0),(-1,0),(0,1),(0,-1)]:
   t=x+dx,y+dy
   if t in mask:mask.remove(t);q.append(t);part.append(t)
 if len(part)>5:components.append(part)
components.sort(key=lambda p:min(x for x,y in p))
assert len(components)==5
boxes=[(75,24,94,47),(94,22,118,47),(119,18,143,47),(143,22,161,47),(161,24,178,47)]
rows=[[0 if old.getpixel((x,y))==(0,0,0) else slots[near((109,0,0),colors)] for x in range(96)] for y in range(32)]
for points,(sx,sy,ex,ey) in zip(components,boxes):
 x0=min(x for x,y in points);x1=max(x for x,y in points);y0=min(y for x,y in points);y1=max(y for x,y in points);part=set(points)
 for x,y in points:
  xx=round(sx+(x-x0)*(ex-sx-1)/(x1-x0));yy=round(sy+(y-y0)*(ey-sy-1)/(y1-y0));r,g,b=source.getpixel((xx,yy))
  top=(x,y-1) not in part;bottom=(x,y+1) not in part
  def isgold(a,b):
   if not (sx<=a<ex and sy<=b<ey):return False
   rr,gg,bb=source.getpixel((a,b));return rr>110 and gg>100 and bb<gg*0.85
  crack=not isgold(xx,yy) and any(isgold(xx-d,yy) and isgold(xx+e,yy) for d in (1,2) for e in (1,2))
  if not isgold(xx,yy):
   gold=[(a,b) for b in range(sy,ey) for a in range(sx,ex) if isgold(a,b)]
   a,b=min(gold,key=lambda p:(p[0]-xx)**2+(p[1]-yy)**2)
   r,g,b=source.getpixel((a,b))
  # Gold luminance carries the source texture; dark fissures remain dark olive.
  v=slots[near((r,g,b),colors)]
  if crack:v=slots[near((109,109,0),colors)]
  if top:v=3
  elif bottom:v=slots[near((182,146,0),colors)]
  rows[y][x]=v
im=Image.new('P',(96,32));im.putpalette([c for rgb in palette for c in rgb]+[0]*(768-45));im.putdata([v for row in rows for v in row]);im.save(ROOT/'assets_png/joust_title_textured.png')
im.convert('RGB').resize((768,256),Image.NEAREST).save(ROOT/'default/native/snes-detail-previews/textured-title-zoom.png')
print('Saved indexed title source; production source geometry preserved.')
