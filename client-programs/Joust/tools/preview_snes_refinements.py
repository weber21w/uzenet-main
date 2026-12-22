"""Refined title/birds and background/font comparisons; preview-only."""
import runpy,json
from PIL import Image,ImageDraw
n=runpy.run_path(str(__import__('pathlib').Path(__file__).with_name('preview_snes_details.py')))
OUT=n['OUT'];PAL=n['PAL'];image=n['image'];label=n['label'];bird=n['bird'];F=n['FAMILIES'];base=n['base'];bg=n['bgrows'];styles=n['styles']
# Only recolor existing scenery pixels. No new geometry or collision surfaces.
variants={'Current':bg,'Warm rock':[[{2:4,7:11,9:10,5:9}.get(c,c) if n['scene'][y][x] is not None else c for x,c in enumerate(row)] for y,row in enumerate(bg)]}
board=Image.new('RGB',(1000,490),(24,27,32));d=ImageDraw.Draw(board)
label(d,(16,10),'Background: same geometry, warmer platform inks',n['BIG'])
for col,(name,rows) in enumerate(variants.items()):
 assert [[bool(c) for c in r] for r in rows]==[[bool(c) for c in r] for r in bg]
 screen=image(rows).convert('RGB')
 for family,f,x,y in [(0,0,25,42),(1,1,73,80),(2,2,113,67),(0,3,52,146),(2,4,102,146)]:
  _,start,rider,_=F[family];im=bird(styles['warm'],start,rider,f);screen.paste(im,(x,y),im)
 label(d,(24+col*490,45),name);board.paste(screen.resize((320,368),Image.NEAREST),(70+col*490,76));screen.save(OUT/('background-'+name.lower().replace(' ','-')+'.png'))
label(d,(16,465),'Preview only. Lava unchanged; current gameplay palette; no extra sprite RAM tiles.',n['SMALL']);board.save(OUT/'background-options.png')
# Decode observed title glyphs directly from the screenshot, not a substitute font.
src=Image.open(n['STUDY']/'joust-title.png').convert('RGB');text='1 PLAYER START';glyphs={}
for i,ch in enumerate(text):
 if ch!=' ':glyphs[ch]=[[int(max(src.getpixel((86+i*6+x,90+y)))>120) for x in range(5)] for y in range(7)]
rows=[[0]*160 for _ in range(8)];n['drawtext'](rows,text,0,0);current=image(rows).convert('RGB')
def render(pitch):
 out=Image.new('RGB',(160,8));px=out.load()
 for i,ch in enumerate(text):
  if ch not in glyphs:continue
  for y,r in enumerate(glyphs[ch]):
   for x,on in enumerate(r):
    if on:px[i*pitch+x+(1 if pitch==8 else 0),y]=(255,255,255)
 return out
board=Image.new('RGB',(1000,385),(24,27,32));d=ImageDraw.Draw(board)
label(d,(16,12),'Font: actual SNES screenshot glyphs at native pixel size',n['BIG'])
for y,title,im in [(62,'Current font / 8-pixel cells',current),(157,'SNES shapes / our 8-pixel cells',render(8)),(252,'SNES original / compact 6-pixel spacing',render(6))]:
 label(d,(16,y),title);board.paste(im.resize((960,48),Image.NEAREST),(16,y+28))
label(d,(16,355),'Observed letters only. Full alphabet, digits and punctuation still need extraction/validation.',n['SMALL']);board.save(OUT/'font-options.png')
print('Refined title/birds, background-options.png and font-options.png written. Shipping ROM unchanged.')

