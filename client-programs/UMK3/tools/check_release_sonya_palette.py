"""Prove that a native palette correction changes only four actor bitmaps."""
import argparse,hashlib,json,struct
from pathlib import Path
from native_picture import Pictures
p=argparse.ArgumentParser();p.add_argument('--candidate',type=Path,required=True);p.add_argument('--reference',type=Path,required=True);a=p.parse_args()
new=a.candidate.resolve();old=a.reference.resolve();pic=Pictures(new);frames=pic.animation(3,36);assert len(frames)==5
meta=json.loads((new/'psx.json').read_text());directory=meta['fighters'][2]['directory'];allowed=[]
for frame in frames[:4]:
 addr,w,_,h,_=struct.unpack_from('<IBbBb',pic.bank,directory+frame*8);allowed.append((addr,addr+w*h//2))
assert len(set(allowed))==4
before=(old/'MK.DAT').read_bytes();after=(new/'MK.DAT').read_bytes();assert len(before)==len(after)
restored=bytearray(after);counts=[]
for left,right in allowed:
 counts.append(sum(a!=b for a,b in zip(before[left:right],after[left:right])));assert counts[-1]>0
 restored[left:right]=before[left:right]
assert bytes(restored)==before,'Unexpected change outside four windup bitmaps, including bounds/geometry'
for name in ('MK.bin','FRONT.DAT','WORLD.DAT','AUDIO.DAT','fighter_slots.json','forming.json','specials.json','casts.json','psx.json'):
 assert (new/name).read_bytes()==(old/name).read_bytes(),('Unrelated data changed',name)
old_rom=(old/'UMK3.UZE').read_bytes();new_rom=(new/'UMK3.UZE').read_bytes();assert len(old_rom)==len(new_rom)
restored=bytearray(new_rom)
for left,right in allowed:restored[61952+left:61952+right]=old_rom[61952+left:61952+right]
assert bytes(restored)==old_rom,'Unexpected ROM/header/payload change outside Sonya pixels'
r=dict(passed=True,uze_sha256=hashlib.sha256(new_rom).hexdigest(),reference_uze_sha256=hashlib.sha256(old_rom).hexdigest(),pixel_ranges=allowed,changed_bytes_per_image=counts,scope='Actual bytes outside four Sonya windup bitmap ranges, including code, native geometry, sounds, arenas, palette statistics and all other graphics, are identical. The separate source-palette oracle checks the new pixels; this does not assert whole-game retail parity.')
(new/'sonya-palette-storage-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
