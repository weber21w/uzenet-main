#!/usr/bin/env python3
"""Make a mixed ROM/RAM native shader fixture from one supplied-game frame."""
from pathlib import Path
import gzip,json,re
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'mode74';WORK=ROOT/'build/mode74';frame=500;BASE=0xA000
with gzip.open(WORK/'world-templates.bin.gz','rb') as f:f.seek(frame*289*32);templates=f.read(289*32)
with gzip.open(WORK/'frames.bin.gz','rb') as f:f.seek(frame*8192);image=f.read(8192)
import struct
m=struct.unpack_from('<10h',(WORK/'extra.bin').read_bytes(),frame*20)
roles={0:m[5],1:m[0],2:m[1],3:m[2],5:5,6:6};fx=m[3]&7;fy=m[4]&7
world=bytearray(136*136)
for ty in range(17):
 for tx in range(17):
  t=templates[(ty*17+tx)*32:(ty*17+tx+1)*32]
  for y in range(8):
   for x in range(8):world[(ty*8+y)*136+tx*8+x]=roles[(t[y*4+x//2]>>(4 if not x&1 else 0))&15]
for y in range(128):
 for x in range(128):world[(y+fy)*136+x+fx]=(image[y*64+x//2]>>(4 if not x&1 else 0))&15
blob=bytearray();dictionary={};mapping=[];ram=bytearray();counts=dict(background_rom=0,foreground_rom=0,foreground_ram=0)
for i in range(289):
 tx=i%17;ty=i//17
 packed=bytes((world[(ty*8+y)*136+tx*8+x]<<4)|world[(ty*8+y)*136+tx*8+x+1] for y in range(8) for x in range(0,8,2))
 t=templates[i*32:(i+1)*32]
 expect=bytes((roles[b>>4]<<4)|roles[b&15] for b in t)
 if packed==expect:
  key=('bg',t);counts['background_rom']+=1
  if key not in dictionary:
   blob.extend(bytes((-len(blob))%32));dictionary[key]=BASE+len(blob);blob.extend(t)
  mapping.append(dictionary[key])
 elif counts['foreground_ram']<16 and i%2:
  mapping.append(len(ram));ram.extend(packed);counts['foreground_ram']+=1
 else:
  expanded=bytes(0x40+world[(ty*8+y)*136+tx*8+x] for y in range(8) for x in range(8))
  key=('fg',expanded);counts['foreground_rom']+=1
  if key not in dictionary:
   blob.extend(bytes((-len(blob))%64));dictionary[key]=(BASE+len(blob))|1;blob.extend(expanded)
  mapping.append(dictionary[key])
map_off=BASE+len(blob);blob.extend(b''.join(x.to_bytes(2,'little') for x in mapping))
ram_off=BASE+len(blob);blob.extend(ram)
paltext=(ROOT/'data/QbertCoprocAssets.h').read_text();pal=bytes(int(x) for x in re.search(r'cp_palette\[\].*?=\s*\{(.*?)\};',paltext,re.S)[1].replace('\n','').split(',') if x.strip())
pal_off=BASE+len(blob);blob.extend(pal)
(OUT/'native-test.bin').write_bytes(blob);(OUT/'native-test-world.bin').write_bytes(world)
(OUT/'NativeTestAssets.S').write_text('.section .tiles,"a",@progbits\n.global native_test_assets\nnative_test_assets:\n.incbin "native-test.bin"\n')
(OUT/'NativeTestAssets.h').write_text(f'#define NATIVE_TEST_MAP {map_off}u\n#define NATIVE_TEST_RAM {ram_off}u\n#define NATIVE_TEST_RAM_BYTES {len(ram)}u\n#define NATIVE_TEST_PAL {pal_off}u\nstatic const u8 native_roles[7] PROGMEM={{{m[5]},{m[0]},{m[1]},{m[2]},0,5,6}};\n')
(ROOT/'verification/mode74-native-fixture.json').write_text(json.dumps(dict(reference_frame=frame,source_camera=list(m[3:5]),source_fine=[fx,fy],cells=counts,asset_bytes=len(blob)),indent=2)+'\n')
print(counts,len(blob))
