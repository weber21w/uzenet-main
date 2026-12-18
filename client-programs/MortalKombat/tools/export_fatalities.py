import json,struct,re
from pathlib import Path
import numpy as np
from PIL import Image
from mk_font import text_image
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
archive=bytearray();offsets=[];sizes=[];records=[]
for i in range(7):
 for j in range(7):
  d=R/f'build/fatal-pair-{i}-{j}';clip=(d/'clip.bin').read_bytes();meta=json.loads((d/'clip.json').read_text());assert len(clip)==meta['bytes']
  offsets.append(len(archive));sizes.append(len(clip));archive.extend(clip);records.append(dict(winner=i,victim=j,offset=offsets[-1],**meta))
(O/'FATAL.DAT').write_bytes(archive)
for j in range(7):
 d=R/f'build/fatal-pair-pit-{j}';clip=(d/'clip.bin').read_bytes();meta=json.loads((d/'clip.json').read_text())
 offsets.append(len(archive));sizes.append(len(clip));archive.extend(clip);records.append(dict(winner='pit',victim=j,offset=offsets[-1],**meta))
(O/'FATAL.DAT').write_bytes(archive)
from reptile_fatal_patches import append
patch_offsets,patches=append(R,archive)
(O/'FATAL.DAT').write_bytes(archive)
m=json.loads((O/'assets.json').read_text());base=m.get('fatality_banner_base',m['asset_bytes']);b=bytearray((O/'MK.DAT').read_bytes()[:base])
im=Image.new('RGBA',(128,24));word=text_image('FATALITY');im.alpha_composite(word,((128-word.width)//2,(24-word.height)//2));mask=(np.asarray(im)[:,:,3]>0).astype(np.uint8);b.extend(((mask[:,::2]<<4)|mask[:,1::2]).tobytes());(O/'MK.DAT').write_bytes(b)
m.update(fatality_banner_base=base,asset_bytes=len(b));(O/'assets.json').write_text(json.dumps(m,indent=2));p=O/'assets.h';p.write_text(re.sub(r'#define MK_ASSET_BYTES \d+UL',f'#define MK_ASSET_BYTES {len(b)}UL',p.read_text()))
h=f'#define MK_FATALITY_BYTES {len(archive)}UL\n#define MK_FATALITY_BANNER_OFFSET {base}UL\n'
for name,values in [('mk_fatal_offsets',offsets),('mk_fatal_sizes',sizes)]:h+='static const u32 '+name+'[56] PROGMEM={'+','.join(str(v)+'UL' for v in values)+'};\n'
h+='static const u32 mk_reptile_fatal_patches[24] PROGMEM={'+','.join(str(v)+'UL' for v in patch_offsets)+'};\n'
(O/'fatality_assets.h').write_text(h);(O/'fatalities.json').write_text(json.dumps(dict(bytes=len(archive),clips=records,max_resident_bytes=max(sizes),frames=100,fields_per_frame=4,reptile_patches=patches),indent=2));print('fatalities',len(archive),'max resident',max(sizes))
