"""Losslessly encode sprite rows as color nibbles and font ROM as pixel pairs."""
import re,struct,zlib
from collections import Counter
from pathlib import Path
def generate(root,course):
 p=root/f'assets/course-{course}/assets.c';raw=p.with_name('assets_source.c');source=raw.read_text()
 arrays={n:(bytes(map(int,v.split(','))) if v else b'') for n,v in re.findall(r'const uint8_t (\w+)\[\] PROGMEM=\{([\d,]*)\}',source)}
 cp=p.parent/'config.h';cfg=cp.with_name('config_source.h')
 if not cfg.exists():cfg.write_bytes(cp.read_bytes())
 config=cfg.read_text();split=int(re.search(r'DIRECT_GLYPH_SPLIT (\d+)',config)[1])*8
 colors=sorted((set(arrays['direct_pair_colors'])|set(arrays['direct_glyph_rows_a'])|set(arrays['direct_glyph_rows_b']))-{254})
 assert len(colors)<=15 and 255 not in colors
 palette=colors+[255];index={v:i for i,v in enumerate(palette)}
 original=list(zip(arrays['direct_pair_colors'][::2],arrays['direct_pair_colors'][1::2]));pairs=original[:]
 if course in (1,2,3,4,5):
  frequencies=Counter(pair for name in ('direct_glyph_rows_a','direct_glyph_rows_b')
      for at in range(0,len(arrays[name]),8)
      for pair in zip(arrays[name][at:at+7],arrays[name][at+1:at+8]) if 254 not in pair and pair not in pairs)
  pairs.extend(pair for pair,n in frequencies.most_common())
 opaque=len(pairs)
 for pair in ((0,0),(0,255),(255,0),(255,255)):
  if pair not in pairs:pairs.append(pair)
 assert len(pairs)<128
 keys=[index[a]|index[b]<<4 for a,b in pairs]
 replacements={}
 for name in ('direct_glyph_rows_a','direct_glyph_rows_b'):
  b=arrays[name];nibbles=[15 if v==254 else index[v] for v in b]
  replacements[name]=bytes(nibbles[i]|nibbles[i+1]<<4 for i in range(0,len(b),2))
 masks=arrays['direct_glyph_masks'];mapping=arrays['direct_glyph_row_map'];mapping=list(struct.unpack('<'+'H'*(len(mapping)//2),mapping)) if 'DIRECT_WIDE_GLYPH_ROWS' in config else mapping;new=[]
 for name,lo,hi in (('a',0,split),('b',split,len(masks))):
  rows={}
  for i,value in zip(mapping[lo:hi],masks[lo:hi]):assert rows.setdefault(i,value)==value
  new.append(f'const uint8_t direct_glyph_masks_{name}[] PROGMEM={{'+','.join(str(rows[i]) for i in range(max(rows)+1 if rows else 0))+'};')
 def array(name,data):return f'const uint8_t {name}[] PROGMEM={{'+','.join(map(str,data))+'};'
 if course not in (1,2,3,4,5):source=re.sub(r'const uint8_t direct_glyph_masks\[\] PROGMEM=\{[\d,]*\};','\n'.join(new),source)
 if course in (2,5):
  shapes=[];mask_map=[]
  reverse=bytes(int(f'{v:08b}'[::-1],2) for v in range(256))
  for at in range(0,len(masks),8):
   original_mask=masks[at:at+8];mirrored=bytes(reverse[v] for v in original_mask)
   shape=min(original_mask,mirrored)
   if shape not in shapes:shapes.append(shape)
   assert len(shapes)<=128
   mask_map.append(shapes.index(shape)|(128 if shape!=original_mask else 0))
  source=re.sub(r'const uint8_t direct_glyph_masks\[\] PROGMEM=\{[\d,]*\};',array('direct_glyph_masks',b''.join(shapes)),source)
  source+='\n'+array('direct_glyph_mask_map',bytes(mask_map))+'\n'+array('direct_reverse_nibble',bytes(int(f'{v:04b}'[::-1],2) for v in range(16)))+'\n'
  config+='\n#define DIRECT_MIRRORED_MASKS 1\n'
 replacements['direct_pair_colors']=bytes(v for pair in pairs for v in pair)
 for name,data in replacements.items():source=re.sub(r'const uint8_t '+name+r'\[\] PROGMEM=\{[\d,]*\};',lambda _:array(name,data),source)
 font=[]
 for mask in arrays['direct_boot_font_masks']:
  for x in range(4):
   pair=(255 if mask&(128>>(x*2)) else 0,255 if mask&(64>>(x*2)) else 0)
   font.append(pairs.index(pair)*2)
 source+='\n'+array('direct_color_palette',palette+[0]*(16-len(palette)))+'\n'+array('direct_pair_base_keys',keys)+'\n'+array('direct_font_tiles',font)+'\n'
 config=re.sub(r'DIRECT_PAIR_BYTES \d+',f'DIRECT_PAIR_BYTES {len(pairs)*2}',config)+f'\n#define DIRECT_PAIR_OPAQUE_PAIRS {opaque}\n'
 block=bytearray(b'\xff'*12288)
 if course in (1,2,3,4,5):
  payload=bytearray();config+='\n#define MM_SPRITES_SPI 1\n'
  data=arrays['direct_world_map'];config+=f'#define DIRECT_WORLD_MAP_SPI {8192+len(payload)}u\n';payload+=data
  config+=f'#define DIRECT_SPRITE_GLYPHS_SPI {8192+len(payload)}u\n'
  for g in range(len(masks)//8):
   bank='a' if g*8<split else 'b'
   raw=replacements['direct_glyph_rows_'+bank]
   for r in range(8):
    at=mapping[g*8+r]*4;payload+=raw[at:at+4]
  for name in ('direct_world_map','direct_glyph_rows_a','direct_glyph_rows_b','direct_glyph_row_map'):
   source=re.sub(r'const uint8_t '+name+r'\[\] PROGMEM=\{[\d,]*\};','',source)
  limit={2:67,3:96,4:96,5:68}.get(course,0)
  if limit:
   offsets=list(map(int,re.search(r'const uint16_t direct_pose_offsets\[\] PROGMEM=\{([\d,]+)',source)[1].split(',')))
   def glyphs(pose):
    if pose==255:return []
    at=offsets[pose];return [arrays['direct_pose_cells'][at+4+i*3] for i in range(arrays['direct_pose_cells'][at])]
   frames=range(96,103) if course==3 else (4,5,6,7,10,11,*range(69,89)) if course==4 else (19,20,21,22,44,45,46,47,51,52,53,54)
   frequent=Counter(g for frame in frames for flags in ((1,2,3,65) if course==4 else (1,65) if course==3 else (1,))
       for g in glyphs(arrays['direct_actor_poses'][arrays['direct_actor_frames'][frame]+(flags&3)+((flags>>4)&4)]))
   priority=[g for g,n in frequent.most_common()]
   if course==3:
    for g in arrays['direct_flat_cells'][2::3]:
     if g not in priority:priority.append(g)
   if course==4:
    for g in arrays['direct_particle_glyphs']:
     if g not in priority:priority.append(g)
   for roll in range(8):
    for seat in range(2):
     for g in glyphs(seat*8+roll):
      if g not in priority:priority.append(g)
   selected=priority[:limit];cache_map=bytes(selected.index(g) if g in selected else 255 for g in range(len(masks)//8))
   if course==3:
    flat_ids=sorted(set(arrays['direct_flat_cells'][2::3]))
    assert flat_ids==list(range(flat_ids[0],flat_ids[-1]+1)) and all(g in selected for g in flat_ids)
    start=len(arrays['direct_world_map'])
    raw_flat=b''.join(payload[start+g*32:start+(g+1)*32] for g in flat_ids)
    source+='\n'+array('direct_flat_raw_glyphs',raw_flat)+'\n'
    config+=f'#define DIRECT_RAW_FIRST {flat_ids[0]}\n#define DIRECT_RAW_COUNT {len(flat_ids)}\n'
   # The immutable SPI block retains every glyph; this flash cache only
   # removes transfers for the busiest enemy poses and marble rolls.
   start=len(arrays['direct_world_map']);cached=b''.join(payload[start+g*32:start+(g+1)*32] for g in selected)
   if course==4:
    config+='#define DIRECT_RAW_FLASH_CACHE 1\n'
    source+='\n'+array('direct_flash_glyph_map',cache_map)+'\n'+array('direct_flash_glyphs',cached)+'\n'
    assert len(priority)<=limit,'Every admitted C4 glyph must fit the flash cache'
   else:
    encoded=bytearray()
    for value in cached:
     lo,hi=value&15,value>>4
     if lo==hi==15:code=63
     elif lo==15:code=(hi<<2)|1
     elif hi==15:code=(lo<<2)|3
     else:code=pairs.index((palette[lo],palette[hi]))*2
     encoded.append(code)
    cached=bytes(encoded)
    decode=bytearray([255]*128)
    for code in cached:
     assert code<128
     decode[code]=keys[code//2] if not code&1 else 255 if code==63 else ((code>>2)|240) if code&2 else ((code>>2)<<4)|15
    source+='\n'+array('direct_flash_glyph_map',cache_map)+'\n'+array('direct_flash_glyphs',cached)+'\n'+array('direct_glyph_decode',decode)+'\n'
   config+='#define DIRECT_FLASH_GLYPHS 1\n'
   if course!=4:config+='#define DIRECT_ENCODED_GLYPHS 1\n'
  assert len(payload)<=9472,(course,len(payload))
  crc=zlib.crc32(payload);config+=f'#define DIRECT_SPI_BYTES {len(payload)}u\n#define DIRECT_SPI_CRC 0x{crc:08x}UL\n'
  block[:12]=b'MMEG'+bytes((1,course))+struct.pack('<HI',len(payload),crc)
  block[512:512+len(payload)]=payload
 (p.parent/'sprite_data.bin').write_bytes(block)
 p.write_text(source);cp.write_text(config)
