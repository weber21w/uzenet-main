"""Original SNES presentation art reduced to the resident 4-bit palette."""
import json
from pathlib import Path
import numpy as np
from PIL import Image,ImageOps
from game_resources import image as resource_image
ROOT=Path(__file__).resolve().parents[1]

def colors(out,meta):
 p=np.array(meta['palettes'],np.int32)
 rgb=np.stack(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85),axis=-1)
 extra=int((out/'assets.h').read_text().split('#define SUPER_BG_COLOR ')[1].split()[0])
 rgb[15]=[(extra&7)*255//7,((extra>>3)&7)*255//7,(extra>>6)*85]
 return rgb

def encode(im,rgb,transparent=False):
 a=np.array(im.convert('RGBA')); c=rgb[1:15] if transparent else rgb
 indices=np.argmin(((a[:,:,:3].astype(np.int32)[:,:,None]-c)**2).sum(axis=3),axis=2).astype(np.uint8)+(1 if transparent else 0)
 if transparent:indices[a[:,:,3]==0]=0
 return bytes(((indices[:,::2]<<4)|indices[:,1::2]).ravel())

def versus_lettering(out,meta):
 rgb=colors(out,meta);names=[]
 for f in json.loads((ROOT/'assets/fighters.json').read_text()):
  name=f.get('key',f['name'].lower());mask=resource_image(f'versus/name-{name}.png').getchannel('A')
  im=Image.new('RGBA',mask.size,tuple(rgb[meta['hud_colors']['LIFE']].astype(int))+(255,));im.putalpha(mask);names.append(im)
 mask=resource_image('versus/vs.png').getchannel('A')
 logo=Image.new('RGBA',mask.size,tuple(rgb[meta['hud_colors']['LIGHT']].astype(int))+(255,));logo.putalpha(mask)
 return names,logo

def banners(out,offset):
 meta=json.loads((out/'assets.json').read_text());rgb=colors(out,meta);result=bytearray();sources=[]
 # The tilemap stores the HDMA-positioned announcement at row 18.
 refs=['prefight/001977','round-starts/003447','round-starts/003447','prefight/002096']
 for i,ref in enumerate(refs):
  page=resource_image(f'banners/round-{i+1}.png')
  pixels=np.array(page);pixels[:,:,:3]=rgb[meta['hud_colors']['LIFE']];page=Image.fromarray(pixels)
  page.save(out/f'round-banner-{i+1}.png');result.extend(encode(page,rgb,True));sources.append(ref)
 (out/'frontend_assets.h').write_text(f'#define BANNER_OFFSET {offset}UL\n#define VS_BG_SLOT 0x380000UL\n#define FRONTEND_MUSIC_SLOT 0x340000UL\n')
 (out/'frontend-source.json').write_text(json.dumps(dict(banner_sources=refs,gen_portrait='assets/select-portraits/gen.png (original menu capture; provenance in sources.json)',round_three_numeral_tiles='BG3 2bpp tiles 0x152..0x15d, palette 7, 3x4',first_round=dict(round=131,fight=254,minimum_unlock=284),later_rounds=dict(round=2,fight=144,minimum_unlock=174),versus_ticks=423,fight_minimum_ticks=30,fight_release='voice completion',lettering_color='solid red',removed_snes_audio_wait=True,distortion='simplified to static lettering'),indent=2))
 return result

def versus(out,meta,stages):
 roster=json.loads((ROOT/'assets/fighters.json').read_text());rgb=colors(out,meta);portraits=[];names,logo=versus_lettering(out,meta)
 for f in roster:
  name=f.get('key',f['name'].lower());portraits.append(resource_image(f'versus/portrait-{name}.png'))
 from frontend_palette import choose,page as palette_page
 palettes=json.loads((out/'frontend-palettes.json').read_text())
 palettes['versus']=choose([(im,1) for im in portraits],meta['palettes'])
 (out/'frontend-palettes.json').write_text(json.dumps(palettes))
 original_rgb=rgb;rgb=np.array(__import__('shared_palette').rgb(palettes['versus']))
 for a in range(len(roster)):
  for b in range(len(roster)):
   raw=np.frombuffer(stages[b][25600:],np.uint8).reshape(128,200);p=np.empty((128,400),np.uint8);p[:,::2]=raw>>4;p[:,1::2]=raw&15
   page=Image.fromarray(original_rgb[p].astype(np.uint8)).convert('RGBA')
   page.alpha_composite(portraits[a],(122,35));page.alpha_composite(ImageOps.mirror(portraits[b]),(218,35));page.alpha_composite(logo,(200-logo.width//2,49))
   for who,x in [(a,152),(b,248)]:
    name=names[who]
    if name:
     page.alpha_composite(name,(x-name.width//2,102))
   if b==1:page.crop((120,0,280,128)).save(out/f'versus-preview-{a}.png')
   if a==0 and b==1:page.crop((120,0,280,128)).save(out/'versus-preview.png')
   yield palette_page(encode(page,rgb),palettes['versus'])

