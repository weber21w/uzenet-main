#!/usr/bin/env python3
"""Extract resident Mode13 background tile catalog exclusively from source ROM.
Original setup is evaluated only to rank CHR/palette keys; runtime scene maps
are produced by native game code. No captured image is a build input.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import sys
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from tile_encoding import pair_tables


def generate(py65_path=None):
 if py65_path:sys.path.insert(0,str(Path(py65_path).resolve()))
 from py65.devices.mpu6502 import MPU
 from runtime_reference import call
 from room_assets import extract_room_data
 paths=['tools/generate_mode13.py','tools/runtime_reference.py','tools/check_graphics.py','tools/check_ppu.py','tools/room_assets.py','tools/tile_encoding.py','tools/rom.py','data/stream-raster.ld',str(Path(sys.modules[MPU.__module__].__file__).resolve())]
 inputs={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
 existing=ROOT/'data/mode13/manifest.json'
 if existing.exists():
  old=json.loads(existing.read_text())
  if old.get('inputs')==inputs and old.get('rom_sha256')==Rom.read(source_rom()).digest and all((existing.parent/p).exists() and sha256((existing.parent/p).read_bytes()).hexdigest()==digest for p,digest in old.get('outputs',{}).items()) and 'raster.ld' in old.get('outputs',{}):
   print('Mode13 assets verified from source bindings');return old
 rom=Rom.read(source_rom());tiles=chr_pixels(rom.chr);frequency=Counter();backgrounds=[]
 for level in range(8):
  initial=bytearray(2048);initial[0]=0x90;initial[1]=0x1e;initial[0x7af]=2;initial[0x7b0]=level;initial[0xe2]=1
  cpu,video,*_=call(MPU,rom,0x9a00,0x9a13,initial,bytes(2084),bytes(3))
  backgrounds.append((cpu[0],video[:1024]))
  metadata=json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])
  for room in metadata['levels'][level]['active_cells']:
   state=bytearray(cpu);state[0xbb]=0;state[0x22:0x25]=bytes([room['x'],room['y'],room['floor']])
   after,view,*_=call(MPU,rom,0xca89,0x7000,state,video,bytes(3))
   backgrounds.append((after[0],view[:1024]))
 # Gameplay atlas; the title frontend retains its separate verified bank.
 mapping=((0,1,2,3),(0,4,2,3),(0,5,2,6),(0,7,2,8))
 encode,vertices=pair_tables()
 def ids(k):return tuple(mapping[k&3][v] for v in tiles[k>>2])
 def pattern(k):
  values=ids(k)
  return bytes(encode[a|b<<4] for a,b in zip(values[::2],values[1::2]))
 for ctrl,nt in backgrounds:
  for y in range(1,29):
   for x in range(32):
    pal=nt[960+(y//4)*8+x//4]>>((y//2%2)*4+(x//2%2)*2)&3
    frequency[((((ctrl>>4)&1)*256+nt[y*32+x])<<2)|pal]+=1
 patterns=Counter()
 for k,n in frequency.items():patterns[pattern(k)]+=n
 selected=[p for p,n in patterns.most_common(191)];assert len(selected)==191
 representative={}
 for k in range(2048):representative.setdefault(pattern(k),k)
 keys=[representative[p] for p in selected]
 lookup={p:i+64 for i,p in enumerate(selected)}
 inverse=bytes(lookup.get(pattern(k),255) for k in range(2048))
 d=ROOT/'data/mode13';write_if_changed(d/'rom-tiles.bin',b''.join(selected)+bytes([254])*32)
 write_if_changed(d/'rom-masks.bin',b''.join(sum(1<<i for i in set(ids(k))).to_bytes(2,'little') for k in keys))
 write_if_changed(d/'rom-keys.bin',inverse)
 write_if_changed(d/'encode.bin',bytes(encode.get(i,254) for i in range(256)))
 write_if_changed(d/'vertices.bin',vertices)
 write_if_changed(d/'bg-identities.bin',bytes(v for row in mapping for v in row))
 # Preserve all other candidates' linker inputs.
 source=(ROOT/'data/stream-raster.ld').read_text().replace('.bss 0x800d00', '.bss 0x800f7c')
 source=source.replace('    KEEP(*(.vectors))', '    KEEP(*(.vectors))\n    spy_m13_vectors_end = .;')
 source=source.replace('    *(.progmem.gcc*)', '    KEEP(*(.progmem.spy_io))\n    KEEP(*(.spy_m13_low))\n    ASSERT(. <= 0x900, "Mode13 low constants overlap ROM tiles");\n    . = 0x900;\n    KEEP(*(.spy_rom_tiles))\n    ASSERT(. == 0x2100, "Mode13 needs192 resident ROM tiles");\n    *(.progmem.gcc*)')
 write_if_changed(d/'raster.ld',source)
 meta=dict(inputs=inputs,catalog_room_views=len(backgrounds),rom_sha256=rom.digest,generator_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),source='Original CHR; original setup and title select catalog frequency only',width=256,height=224,ram_tiles=64,rom_tiles=192,keys=[dict(key=k,chr_tile=k>>2,palette=k&3,chr_offset=(k>>2)*16,rom_file_offset=16+32768+(k>>2)*16,frequency=patterns[pattern(k)]) for k in keys],outputs={p.name:sha256(p.read_bytes()).hexdigest() for p in d.iterdir() if p.suffix in ('.bin','.ld')})
 write_if_changed(d/'manifest.json',json.dumps(meta,indent=2)+'\n')
 print('Mode13: 256x224,64 RAM tiles,192 ROM-derived background tiles')
 return meta

if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--py65-path');generate(p.parse_args().py65_path)
