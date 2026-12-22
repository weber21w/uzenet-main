"""Offline SNES color feasibility study; does not alter shipping graphics."""
from pathlib import Path
import argparse,hashlib,json,re,collections
from PIL import Image,ImageDraw
from mode13_palette import MODE13_PALETTE_RGB888 as PAL,rgb332_to_rgb888,pack_extended_pair
ROOT=Path(__file__).resolve().parents[1]
def near(rgb,palette):return min(range(len(palette)),key=lambda i:sum((a-b)**2 for a,b in zip(rgb,palette[i])))
def packbits(raw):
 out=[];i=0
 while i<len(raw):
  run=1
  while i+run<len(raw) and raw[i+run]==raw[i] and run<128:run+=1
  if run>=3:out.extend((127+run,raw[i]));i+=run
  else:
   start=i;i+=run
   while i<len(raw) and i-start<128:
    run=1
    while i+run<len(raw) and raw[i+run]==raw[i] and run<128:run+=1
    if run>=3:break
    i+=min(run,128-(i-start))
   out.extend((i-start-1,*raw[start:i]))
 return bytes(out)
def pixels_to_tiles(indices,w,h):
 tiles=[]
 for ty in range(0,h,8):
  for tx in range(0,w,8):
   tile=tuple(indices[(ty+y)*w+tx+x] for y in range(8) for x in range(8))
   if any(tile) and tile not in tiles:tiles.append(tile)
 return tiles
def payload(tiles):return bytes(pack_extended_pair(t[i],t[i+1]) for t in tiles for i in range(0,64,2))
def optimized_palette(image,dac):
 colors=collections.Counter(image.getdata());palette=[(0,0,0),(255,255,85),(255,255,255)]
 while len(palette)<14:
  rgb=max(colors,key=lambda c:colors[c]**0.5*sum((a-b)**2 for a,b in zip(c,palette[near(c,palette)])))
  candidate=dac[near(rgb,dac)]
  if candidate in palette:break
  palette.append(candidate)
 for _ in range(20):
  groups=[[] for c in palette]
  for rgb,weight in colors.items():groups[near(rgb,palette)].append((rgb,weight))
  updated=palette[:3]
  for group,old in zip(groups[3:],palette[3:]):
   if not group:updated.append(old);continue
   total=sum(n for c,n in group);mean=tuple(sum(c[k]*n for c,n in group)/total for k in range(3));updated.append(dac[near(mean,dac)])
  if updated==palette:break
  palette=updated
 return palette
def mapped(image,palette):
 lookup={c:palette[near(c,palette)] for c in set(image.getdata())};out=Image.new('RGB',image.size);out.putdata([lookup[c] for c in image.getdata()]);return out
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--captures',type=Path,default=ROOT/'default/native/snes-reference');a=p.parse_args();folder=a.captures
 dac=[rgb332_to_rgb888(i) for i in range(256)];rows=[]
 for name in ['joust-title','joust-play120','joust-play300','joust-play600']:
  im=Image.open(folder/(name+'.png')).convert('RGB');colors=im.getcolors(1000000)
  rows.append(dict(frame=name,dimensions=list(im.size),visible_rgb_colors=len(colors),nearest_full_dac_colors=len({near(rgb,dac) for n,rgb in colors}),nearest_current_palette_colors=len({near(rgb,PAL) for n,rgb in colors})))
 source=Image.open(folder/'joust-title.png').convert('RGB').crop((42,12,216,60));old=Image.open(ROOT/'generated/joust_title.png').convert('RGB')
 slots=[i for i in range(15) if i!=6];current=[PAL[i] for i in slots];custom=optimized_palette(source,dac)
 current_image=mapped(source,current);custom_image=mapped(source,custom);custom_image.save(folder/'logo-title-palette.png');current_image.save(folder/'logo-current-palette.png')
 size=(96,32);test=source.resize(size,Image.NEAREST);mapped_test=mapped(test,custom)
 slot_map=[0,3,12,1,2,4,5,7,8,9,10,11,13,14]
 indices=[slot_map[custom.index(c)] for c in mapped_test.getdata()];assert 6 not in indices
 mapped_test.save(folder/'title-96x32-trial.png');tiles=pixels_to_tiles(indices,*size)
 old_header=(ROOT/'generated/joust_title.h').read_text();old_packed=sum(len(re.findall(r'\d+',re.search(name+r'\[\].*?= \{(.*?)\};',old_header,re.S)[1])) for name in ('TitleBits','TitleMore'))
 # Estimation only: exact pair bytes and PackBits; code/metadata/linker padding excluded.
 data=packbits(payload(tiles));current_logo_tiles=int(re.search(r'TITLE_TILE_COUNT (\d+)',old_header)[1])
 report=dict(rom_name=next((ROOT/'assets').glob('*.sfc')).name,rom_sha256=hashlib.sha256(next((ROOT/'assets').glob('*.sfc')).read_bytes()).hexdigest(),captures=rows,method='Observed RGB565 emulator captures; minimum squared RGB distance to all 256 DAC values or current fixed 15-slot palette. These frames do not bound every wave/effect.',title=dict(source_crop=[42,12,216,60],source_colors=len(set(source.getdata())),optimized_title_colors=len(set(custom_image.getdata())),palette_rgb=custom,palette_slots={slot_map[i]:rgb for i,rgb in enumerate(custom)},reserved_border_slot=6,current_logo_tiles=current_logo_tiles,current_border_tiles=3,current_packed_bytes=old_packed,resize_trial_dimensions=list(size),resize_trial_unique_logo_tiles=len(tiles),resize_trial_tiles_with_border=len(tiles)+3,resize_trial_packbits_bytes=len(data),resize_trial_data_growth=len(data)-old_packed,estimate_excludes='Decoder, palette restoration, tile-map metadata, linker placement/padding and preserving current logo silhouette. A title-only palette requires restoring gameplay colors on exit.'),gameplay=dict(global_palette_slots=15,source_sprite_format='Current sprites already packed 4bpp with color 15 transparent',mask_preserving_recolor='Same dimensions and transparency mask retain destination-cell coverage; changed tile/row sharing can increase flash.',rom_build_unchanged=54,ram_tiles_unchanged=49),hardware_measured=False)
 (folder/'color-study.json').write_text(json.dumps(report,indent=2)+'\n')
 board=Image.new('RGB',(1160,720),(25,27,32));d=ImageDraw.Draw(board)
 def label(x,y,s):d.text((x,y),s,fill='white')
 label(24,14,'SNES reference color study - previews only; shipping build 54 is unchanged')
 label(24,47,'Current 7800-derived title: 2 visible inks');board.paste(old.resize((384,128),Image.NEAREST),(24,75))
 label(600,47,'SNES source banner: '+str(report['title']['source_colors'])+' colors');board.paste(source.resize((522,144),Image.NEAREST),(600,75))
 label(24,248,'SNES banner mapped to current game colors (border slot excluded)');board.paste(current_image.resize((522,144),Image.NEAREST),(24,275))
 label(600,248,'SNES banner with a separate 14-color title palette');board.paste(custom_image.resize((522,144),Image.NEAREST),(600,275))
 label(24,449,'Bottom previews retain SNES resolution for color comparison; they are not imported game assets.')
 label(24,472,'Production transfer should preserve our existing silhouettes, dimensions, animation anchors and transparency.')
 label(24,519,'Actual 96x32 raster trial - separate title palette, enlarged 4x')
 board.paste(mapped_test.resize((384,128),Image.NEAREST),(24,548))
 label(450,560,f"{len(tiles)} unique logo tiles + 3 border tiles = {len(tiles)+3} of 49 RAM tiles")
 label(450,586,f"Compressed artwork: {len(data)} bytes, +{len(data)-old_packed} versus current title data")
 label(450,612,'Decoder/palette restoration/map/linker costs still need a real build.')
 label(450,638,'This resize trial is a feasibility preview, not an approved replacement.')
 board.save(folder/'color-comparison.png')
 print(json.dumps(dict(captures=rows,title=report['title']),indent=2))
