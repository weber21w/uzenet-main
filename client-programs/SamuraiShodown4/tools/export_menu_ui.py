"""Resident title/pause panels and original KO lettering; shared banner blitter."""
import json,re
from pathlib import Path
import numpy as np
from PIL import Image
from export_frontend import colors,encode
from game_resources import image as resource_image
from hud_assets import GLYPHS

ROOT=Path(__file__).resolve().parents[1]
UI_SLOT=0x3ace00

def generate(out,meta,fresh=False):
 if fresh:
  meta.pop('ui_disk_offset',None);meta.pop('announcer_disk_offset',None)
 rgb=colors(out,meta);red=tuple(rgb[2].astype(int))+(255,);white=tuple(rgb[14].astype(int))+(255,);black=tuple(rgb[1].astype(int))+(255,)
 def text(im,label,y,color,scale=1,x=None):
  if x is None:x=(96-(len(label)*4-1)*scale)//2
  for i,ch in enumerate(label):
   if ch==' ':continue
   glyph=GLYPHS.get(ch,{'1':'010110010010111','2':'110001010100111','<':'001010100010001','>':'100010001010100'}.get(ch))
   assert glyph,ch
   for yy in range(5):
    for xx in range(3):
     if glyph[yy*3+xx]=='1':im.paste(color,(x+(i*4+xx)*scale,y+yy*scale,x+(i*4+xx+1)*scale,y+(yy+1)*scale))
 # Keep existing READY/FIGHT pixels exactly, and add KO from the source BG3.
 old=int(re.search(r'BANNER_OFFSET (\d+)',(out/'frontend_assets.h').read_text())[1])
 if old==UI_SLOT:
  disk=meta['ui_disk_offset']
 else:disk=old
 with (out/'WALK.DAT').open('rb') as f:f.seek(disk);blob=bytearray(f.read(4*1152))
 source='round-end-ryu/002520'
 ko=resource_image('banners/ko.png')
 page=Image.new('RGBA',(96,24));ink=Image.new('RGBA',ko.size,red);ink.putalpha(ko.getchannel('A'));page.alpha_composite(ink,((96-ko.width)//2,(24-ko.height)//2));page.save(out/'round-banner-5.png');blob.extend(encode(page,rgb,True))
 for selected in range(2):
  page=Image.new('RGBA',(96,24),black)
  for i,label in enumerate(('BACK','QUIT')):
   if i==selected:page.paste(red,(0,i*12,96,i*12+12))
   text(page,label,i*12+1,white,2)
  page.save(out/f'pause-{selected}.png');blob.extend(encode(page,rgb,True))
 for selected in range(3):
  for difficulty in ('EASY','MED','HARD'):
   page=Image.new('RGBA',(96,24),black)
   for i,label in enumerate(('SINGLE '+difficulty,'VERSUS','UZENET')):
    if i==selected:page.paste(red,(0,i*8,96,i*8+7))
    text(page,label,i*8+1,white)
   blob.extend(encode(page,rgb,True))
 for player in (1,2):
  page=Image.new('RGBA',(96,24));page.paste(black,(78,0,96,9));text(page,'P'+str(player),2,white,x=81)
  blob.extend(encode(page,rgb,True))
 assert len(blob)==18*1152 and UI_SLOT+len(blob)<=0x3c0000
 # Match the streaming title exactly; leave only the menu band blank.
 from shared_palette import rgb as dac_rgb
 from frontend_palette import page as palette_page,choose,indexer
 title=resource_image('intro/still-3936.png').convert('RGB').resize((160,118),Image.Resampling.LANCZOS)
 title.paste((0,0,0),(0,86,160,118))
 title_palette=choose([(title,1)],meta['palettes'])
 palettes=json.loads((out/'frontend-palettes.json').read_text());palettes['title']=title_palette
 (out/'frontend-palettes.json').write_text(json.dumps(palettes))
 rgb=dac_rgb(title_palette);a=indexer(title_palette)(title)
 page=np.full((128,400),1,np.uint8);page[:6,120:280]=a[:6];page[16:,120:280]=a[6:]
 packed=palette_page(((page[:,::2]<<4)|page[:,1::2]).tobytes(),title_palette)
 Image.fromarray(rgb[page[:,120:280]].astype(np.uint8)).save(out/'title-menu-base.png')
 with (out/'WALK.DAT').open('r+b') as f:
  f.seek(meta['title_offset']);f.write(packed)
  offset=meta.get('ui_disk_offset',meta['archive_bytes']);f.seek(offset);f.write(blob)
  if 'announcer_disk_offset' not in meta:f.truncate()
 meta.update(ui_disk_offset=offset,ui_bytes=len(blob),ui_slot=UI_SLOT,archive_bytes=meta['archive_bytes'] if 'announcer_disk_offset' in meta else offset+len(blob),ko_source=source)
 (out/'assets.json').write_text(json.dumps(meta,indent=2))
 header=out/'archive_assets.h';header.write_text(re.sub(r'#define ARCHIVE_BYTES \d+UL',f'#define ARCHIVE_BYTES {meta["archive_bytes"]}UL',header.read_text()))
 (out/'frontend_assets.h').write_text(f'#define BANNER_OFFSET {UI_SLOT}UL\n#define UI_DISK_OFFSET {offset}UL\n#define UI_BYTES {len(blob)}UL\n#define VS_BG_SLOT 0x380000UL\n#define FRONTEND_MUSIC_SLOT 0x340000UL\n')
 return meta

if __name__=='__main__':
 out=ROOT/'build/audio-fifo';generate(out,json.loads((out/'assets.json').read_text()))
