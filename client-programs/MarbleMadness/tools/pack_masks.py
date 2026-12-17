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
 if course==3:
  shapes=list(dict.fromkeys(masks[i:i+8]for i in range(0,len(masks),8)))
  assert len(shapes)<128
  source=re.sub(r'const uint8_t direct_glyph_masks\[\] PROGMEM=\{[\d,]*\};',array('direct_glyph_masks',b''.join(shapes)),source)
  source+='\n'+array('direct_glyph_mask_map',bytes(shapes.index(masks[i:i+8])for i in range(0,len(masks),8)))+'\n'
  config+='\n#define DIRECT_SHARED_MASKS 1\n'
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
  limit={2:67,3:92,4:104,5:76}.get(course,0)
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
   if course==4:
    for frame in range(15,19):
     for flags in (2,3):
      for g in glyphs(arrays['direct_actor_poses'][arrays['direct_actor_frames'][frame]+flags]):
       if g not in priority:priority.append(g)
   for roll in range(8):
    for seat in range(2):
     for g in glyphs(seat*8+roll):
      if g not in priority:priority.append(g)
   if course==3:
    flat_priority=list(dict.fromkeys(arrays['direct_flat_cells'][2::3]))
    priority=flat_priority+[g for g in priority if g not in flat_priority]
   selected=priority[:limit]
   if course==3:
    # High-entropy flat glyphs cost no less as rows. Retain those raw,
    # then spend at most512 bytes on other expensive-to-compress hot glyphs.
    raw_selected=flat_priority[:];remaining=[g for g in selected if g not in raw_selected]
    sprite_at=len(arrays['direct_world_map'])
    rowsets={g:set(bytes(payload[sprite_at+g*32+i:sprite_at+g*32+i+4])for i in range(0,32,4))for g in remaining}
    initial=32*len(raw_selected)+8*len(remaining)+4*len(set().union(*(rowsets[g]for g in remaining)))
    size=initial
    while remaining:
     refs=Counter(row for g in remaining for row in rowsets[g]);choices=[]
     for g in remaining:
      delta=24-4*sum(refs[row]==1 for row in rowsets[g])
      if size+delta<=initial+512:choices.append(((100000 if delta<=0 else 0)+(frequent[g]+1)/max(1,delta),-delta,g,delta))
     if not choices:break
     _,_,g,delta=max(choices);raw_selected.append(g);remaining.remove(g);size+=delta
    selected=raw_selected+remaining
   cache_map=bytes(selected.index(g) if g in selected else 255 for g in range(len(masks)//8))
   if course==3:
    flat_ids=sorted(set(arrays['direct_flat_cells'][2::3]))
    assert all(g in selected for g in flat_ids)
    # Flatten cells share the common cache. Decode odd pixel boundaries
    # rather than retain a duplicate 768-byte raw copy in application flash.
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
    if course==3:
     prefix=len(raw_selected);suffix=cached[prefix*32:]
     bb=list(dict.fromkeys(suffix[i:i+4]for i in range(0,len(suffix),4)));assert len(bb)<=256
     rowmap=bytes(bb.index(suffix[i:i+4])for i in range(0,len(suffix),4))
     source+='\n'+array('direct_flash_glyph_map',cache_map)+'\n'+array('direct_flash_raw_prefix',cached[:prefix*32])+'\n'+array('direct_flash_glyph_row_map',rowmap)+'\n'+array('direct_flash_rows_b',b''.join(bb))+'\n'+array('direct_glyph_decode',decode)+'\n'
     config+=f'#define DIRECT_FLASH_ROW_CACHE {prefix}\n'
    elif course==5:
     choices=[]
     for cut0 in range(1,len(cached)//32):
      aa=list(dict.fromkeys(cached[i:i+4]for i in range(0,cut0*32,4)))
      bb=list(dict.fromkeys(cached[i:i+4]for i in range(cut0*32,len(cached),4)))
      if len(aa)<=256 and len(bb)<=256:choices.append((4*(len(aa)+len(bb)),cut0,aa,bb))
     _,cut0,aa,bb=min(choices,key=lambda row:row[0])
     rowmap=bytes((aa if i<cut0*32 else bb).index(cached[i:i+4])for i in range(0,len(cached),4))
     source+='\n'+array('direct_flash_glyph_map',cache_map)+'\n'+array('direct_flash_glyph_row_map',rowmap)+'\n'+array('direct_flash_rows_a',b''.join(aa))+'\n'+array('direct_flash_rows_b',b''.join(bb))+'\n'+array('direct_glyph_decode',decode)+'\n'
     config+=f'#define DIRECT_FLASH_ROW_CACHE {cut0}\n'
    else:
     source+='\n'+array('direct_flash_glyph_map',cache_map)+'\n'+array('direct_flash_glyphs',cached)+'\n'+array('direct_glyph_decode',decode)+'\n'
   config+='#define DIRECT_FLASH_GLYPHS 1\n'
   if course!=4:config+='#define DIRECT_ENCODED_GLYPHS 1\n'
  if course==5:
   at=len(arrays['direct_world_map']);raw=bytes(payload[at:]);rows=list(dict.fromkeys(raw[i:i+4]for i in range(0,len(raw),4)))
   assert len(rows)<16384
   mapping=b''.join(rows.index(raw[i:i+4]).to_bytes(2,'little')for i in range(0,len(raw),4))
   payload[at:]=mapping
   config+=f'#define DIRECT_SPI_GLYPH_ROWS {8192+len(payload)}u\n'
   payload+=b''.join(rows)
  if course in (3,5):
   config+=f'#define DIRECT_DYNAMIC_PATCHES_SPI {8192+len(payload)}u\n'
   payload+=arrays['direct_dynamic_patches']
   source=re.sub(r'const uint8_t direct_dynamic_patches\[\] PROGMEM=\{[\d,]*\};','',source)
  assert len(payload)<=9472,(course,len(payload))
  crc=zlib.crc32(payload);config+=f'#define DIRECT_SPI_BYTES {len(payload)}u\n#define DIRECT_SPI_CRC 0x{crc:08x}UL\n'
  block[:12]=b'MMEG'+bytes((1,course))+struct.pack('<HI',len(payload),crc)
  block[512:512+len(payload)]=payload
 (p.parent/'sprite_data.bin').write_bytes(block)
 p.write_text(source);cp.write_text(config)
