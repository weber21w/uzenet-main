"""Losslessly encode sprite rows as color nibbles and font ROM as pixel pairs."""
import re
from pathlib import Path
def generate(root,course):
 p=root/f'assets/course-{course}/assets.c';raw=p.with_name('assets_source.c');source=raw.read_text()
 arrays={n:bytes(map(int,v.split(','))) for n,v in re.findall(r'const uint8_t (\w+)\[\] PROGMEM=\{([\d,]+)\}',source)}
 cp=p.parent/'config.h';cfg=cp.with_name('config_source.h')
 if not cfg.exists():cfg.write_bytes(cp.read_bytes())
 config=cfg.read_text();split=int(re.search(r'DIRECT_GLYPH_SPLIT (\d+)',config)[1])*8
 colors=sorted((set(arrays['direct_pair_colors'])|set(arrays['direct_glyph_rows_a'])|set(arrays['direct_glyph_rows_b']))-{254})
 assert len(colors)<=15 and 255 not in colors
 palette=colors+[255];index={v:i for i,v in enumerate(palette)}
 original=list(zip(arrays['direct_pair_colors'][::2],arrays['direct_pair_colors'][1::2]));pairs=original[:]
 for pair in ((0,0),(0,255),(255,0),(255,255)):
  if pair not in pairs:pairs.append(pair)
 assert len(pairs)<128
 keys=[index[a]|index[b]<<4 for a,b in pairs]
 replacements={}
 for name in ('direct_glyph_rows_a','direct_glyph_rows_b'):
  b=arrays[name];nibbles=[15 if v==254 else index[v] for v in b]
  replacements[name]=bytes(nibbles[i]|nibbles[i+1]<<4 for i in range(0,len(b),2))
 masks=arrays['direct_glyph_masks'];mapping=arrays['direct_glyph_row_map'];new=[]
 for name,lo,hi in (('a',0,split),('b',split,len(masks))):
  rows={}
  for i,value in zip(mapping[lo:hi],masks[lo:hi]):assert rows.setdefault(i,value)==value
  new.append(f'const uint8_t direct_glyph_masks_{name}[] PROGMEM={{'+','.join(str(rows[i]) for i in range(max(rows)+1))+'};')
 def array(name,data):return f'const uint8_t {name}[] PROGMEM={{'+','.join(map(str,data))+'};'
 source=re.sub(r'const uint8_t direct_glyph_masks\[\] PROGMEM=\{[\d,]+\};','\n'.join(new),source)
 replacements['direct_pair_colors']=bytes(v for pair in pairs for v in pair)
 for name,data in replacements.items():source=re.sub(r'const uint8_t '+name+r'\[\] PROGMEM=\{[\d,]+\};',lambda _:array(name,data),source)
 font=[]
 for mask in arrays['direct_boot_font_masks']:
  for x in range(4):
   pair=(255 if mask&(128>>(x*2)) else 0,255 if mask&(64>>(x*2)) else 0)
   font.append(pairs.index(pair)*2)
 source+='\n'+array('direct_color_palette',palette+[0]*(16-len(palette)))+'\n'+array('direct_pair_base_keys',keys)+'\n'+array('direct_font_tiles',font)+'\n'
 p.write_text(source);cp.write_text(re.sub(r'DIRECT_PAIR_BYTES \d+',f'DIRECT_PAIR_BYTES {len(pairs)*2}',config)+f'\n#define DIRECT_PAIR_OPAQUE_PAIRS {len(original)}\n')
