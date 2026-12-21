"""Rebuild display assets from the supplied Amiga remake's original canvases.

Import once with --source PATH/AMIGA; subsequent runs use reference/amiga-assets.
Game imagery shares a cropped 240x128 -> 160x128 transform. Never trim poses.
"""
from pathlib import Path
from PIL import Image,ImageDraw
import argparse,collections,hashlib,json,shutil,subprocess,sys,importlib.util
from stage_details import adapt_stage,adapt_display
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--source',type=Path);a=p.parse_args()
original=R/'reference/amiga-assets';original.mkdir(exist_ok=True)
spec=importlib.util.spec_from_file_location('spans',R/'resources/make-debug-sprites.py')
spans=importlib.util.module_from_spec(spec);spec.loader.exec_module(spans)
names={
 'blood':'sprites/sang.gif','drax1':'sprites/drax1.gif','drax2':'sprites/drax2.gif',
 'marianna1':'sprites/marianna.gif','marianna2':'sprites/marianna.gif',
 'stand':'spritesA/debout.gif','guard-hi':'spritesA/protegeH.gif','guard-mid':'spritesA/protegeD.gif',
 'shadow-hd':'spritesA/teteombre.gif',
}
for output,source,numbers in [('crouch','assis',(1,2)),('idle','attente',(1,2,3)),
 ('walk','marche',(1,2,3)),('jump','saut',(1,2)),('front','front',(1,2,3)),
 ('middle','devant',(1,2,3)),('neck','cou',(2,3)),('knee','genou',(1,3)),
 ('kick','pied',(1,2)),('spin','retourne',(1,2,3)),('roll','roulade',(1,2,3,5)),
 ('victory','vainqueur',(1,2,3)),('touche','touche',(1,2)),('fall','tombe',(1,2,3)),
 ('decap','decap',(1,2,3,4)),('head','tetedecap',(1,2,3,4,5,6)),
 ('headbutt','tete',(1,2)),('web_od','toile',(1,2,3,4))]:
 for i in numbers:names[output+str(i)]=f'spritesA/{source}{i}.gif'
for i in (1,2,3):names['death'+str(i)]=f'spritesA/mort{i+1}.gif'
for i in (1,2,3,4):names['gnome'+str(i)]=f'sprites/gnome{i}.gif'
for i in (1,2,3):names['fire'+str(i)]=f'sprites/feu{i}.gif'
backgrounds={'bg-arena':'stage/arene.gif','bg-forest':'stage/foret.gif',
 'bg-plaine':'stage/plaine.gif','bg-throne':'stage/trone.gif',
 'bg-title':'menu/titre.png','bg-menu':'menu/menu.png','bg-boss':'stage/arene.gif'}
needed=set(names.values())|set(backgrounds.values())
for rel in sorted(needed):
 dest=original/rel
 if a.source:
  src=a.source/rel;assert src.is_file(),src
  dest.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(src,dest)
 assert dest.is_file(),f'Missing original {dest}; import with --source'

def resize(im,zoom=True):
 # Select the left/top sample of each destination cell, matching our coordinate
 # transform. Pillow's default nearest centres can shift a pose's foot by 1 px.
 nx,dx,ny,dy=(2,3,1,1) if zoom else (1,2,16,25)
 w,h=im.size;out=Image.new(im.mode,((w*nx+dx-1)//dx,(h*ny+dy-1)//dy))
 out.putdata([im.getpixel((min(w-1,x*dx//nx),min(h-1,y*dy//ny)))
              for y in range(out.height) for x in range(out.width)])
 return out

manifest={'transform':{'source':[320,200],'crop':[40,72,280,200],'display':[160,128],
                       'x':'2*(x-40)/3','y':'y-72'},
          'trimmed':False,'assets':[],'unused_legacy_frames':['life1','life2','shadow-j1','shadow-j2']}
target=list(spans.TARGET_INDEX)
for name,rel in sorted(names.items()):
 im=resize(Image.open(original/rel).convert('RGBA'))
 # Preserve transparent canvas; map opaque original colors to the stable
 # fighter slots required by all stage palettes and the second-player tint.
 candidates=target if name.startswith('fire') else [t for t in target if spans.TARGET_INDEX[t] not in (5,7)]
 keyed=name.startswith('fire')
 im.putdata([spans.TRANS if c[3]==0 or (keyed and c[:3]==(255,0,255)) else min(candidates,key=lambda t:sum((c[i]-t[i])**2 for i in range(3)))
             for c in im.getdata()])
 im.save(R/f'resources/gfx/{name}.png')
 manifest['assets'].append({'output':name,'source':rel,'size':list(im.size),'scale':[2,3,1,1],
                           **({'color_key':[255,0,255]} if keyed else {})})
for name,rel in backgrounds.items():
 im=Image.open(original/rel).convert('RGB');assert im.size==(320,200),(rel,im.size)
 rectangles=[[114,95,129,100],[109,100,134,114]] if name=='bg-boss' else []
 for rectangle in rectangles:ImageDraw.Draw(im).rectangle(rectangle,fill=(0,0,0))
 im,details=adapt_stage(name,im,original)
 zoom=name not in ('bg-title','bg-menu')
 crop=[40,72,280,200] if zoom else [0,0,320,200]
 im=resize(im.crop(crop),zoom)
 im,display_details=adapt_display(name,im,original)
 im.save(R/f'resources/gfx/{name}.png')
 # Keep every actor's color slots stable, including the gnome's greens.
 fixed={0:(0,0,0),1:(255,182,145),2:(72,72,72),3:(255,0,0),
        4:(218,145,72),5:(34,34,153),6:(208,128,0),7:(255,255,255),8:(109,0,218),9:(160,48,16),10:(0,145,0),12:(0,255,0)}
 # Drax's tan slot is unused in the forest. Keep its original tree browns
 # after reserving two independent opponent slots; the boss retains tan.
 if name=='bg-forest':fixed[4]=(102,68,17)
 colors=[(0,0,0)]*16
 for slot,color in fixed.items():colors[slot]=color
 dac=lambda c:((c[0]&224)>>5)|((c[1]&224)>>2)|(c[2]&192)
 used={dac(c) for c in fixed.values()};slots=iter(i for i in range(16) if i not in fixed)
 quant=im.quantize(colors=16,method=Image.Quantize.MEDIANCUT).convert('RGB')
 for color,_ in collections.Counter(quant.getdata()).most_common():
  if dac(color) in used:continue
  slot=next(slots,None)
  if slot is None:break
  colors[slot]=color;used.add(dac(color))
 pal=Image.new('RGB',(16,1));pal.putdata(colors[:16])
 pal.save(R/'resources/palette'/(name[3:]+'-palette.png'))
 manifest['assets'].append({'output':name,'source':rel,'size':list(im.size),
                            'crop':crop,'scale':[2,3,1,1] if zoom else [1,2,16,25],
                            'stage_details':details,
                            'display_details':display_details,
                            **({'black_rectangles':rectangles} if rectangles else {})})

# Use the bundled GPL Uzebox 8x8 font for the original ending strings. Keep a
# local copy so source releases do not depend on the parent gfx directory.
font_path=R/'reference/uzebox-font-8x8.png'
if not font_path.exists():shutil.copyfile(R.parents[1]/'gfx/fonts/8x8/font-8x8-full.png',font_path)
font=Image.open(font_path).convert('RGB');ending_raw=bytearray()
for name,text in [('win','Thanks big boy.'),('lose','Your end has come!')]:
 canvas=Image.new('RGBA',(len(text)*8,8),(34,34,153,255))
 for col,char in enumerate(text):
  tile=ord(char)-32
  for y in range(8):
   for x in range(8):
    if font.getpixel(((tile%16)*8+x,(tile//16)*8+y))==(255,255,255):canvas.putpixel((col*8+x,y),(0,0,0,255))
 canvas=resize(canvas);half=canvas.width//2
 for y in range(8):
  for x in range(0,canvas.width,2):
   colors=[0 if canvas.getpixel((x+d,y))[:3]==(0,0,0) else 5 for d in (0,1)]
   ending_raw.append((colors[0]<<4)|colors[1])
 for i in range(2):canvas.crop((i*half,0,(i+1)*half,8)).save(R/f'resources/gfx/ending-{name}{i+1}.png')
 manifest.setdefault('generated',[]).append({'text':text,'source':'reference/uzebox-font-8x8.png',
  'sha256':hashlib.sha256(font_path.read_bytes()).hexdigest(),'size':list(canvas.size)})
(R/'data/ending-text.raw').write_bytes(ending_raw)

# Keep the logical ID order stable; only the geometry changes.
ids=['/* Original Amiga canvases; generated by tools/rip_amiga.py. */','#define SPRITE_DATA_SIZE 0']
for i,name in enumerate(spans.FRAME_NAMES):ids.append(f'#define SPR_{spans.cident(name)} {i}')
for dimension,label in ((0,'widths'),(1,'heights')):
 ids.append(f'const unsigned char sprite_{label}[] PROGMEM = {{')
 ids.extend(f' {Image.open(R/f"resources/gfx/{name}.png").size[dimension]}, /* {name} */' for name in spans.FRAME_NAMES)
 ids.append('};')
(R/'data/sprite-ids.inc').write_text('\n'.join(ids)+'\n')
for rel in sorted(needed):
 manifest.setdefault('original_sha256',{})[rel]=hashlib.sha256((original/rel).read_bytes()).hexdigest()
(R/'data/amiga-graphics.json').write_text(json.dumps(manifest,indent=2)+'\n')
for script in ('resources/make-bg-dat.py','resources/make-debug-sprites.py'):
 subprocess.run([sys.executable,str(R/script)],check=True)
print('Re-ripped',len(manifest['assets']),'assets from original canvases')
