"""Original-ROM exit selector versus every SD phase-directory entry."""
from pathlib import Path
import json,sys,hashlib
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU

def main():
 meta=json.loads((ROOT/'default/exit-variants.json').read_text());rom=list((ROOT/'build/exit2842/exit-1108.cpu').read_bytes());checks=0
 for room in meta['levels']:
  blob=(ROOT/f'default/LVL{room["level"]:03d}.DAT').read_bytes();count=room['count'];size=room['pack_bytes']
  assert len(blob)==512+count*size and blob[508:511]==b'GEX' and blob[511]==count
  for seed in (range(32) if room['level'] in (18,23) else (room['seed'],)):
   for phase in range(256):
    m=rom.copy();m[5]=(phase-1)&255;m[0x26]=room['salt'];m[0x75]=count;m[0xa8]=seed
    c=MPU(memory=m);c.pc=0x83bd;c.x=0
    for _ in range(3000):
     if c.pc==0x83d3:break
     c.step()
    else:raise AssertionError(hex(c.pc))
    assert blob[((phase-1)^seed)+1 & 255]==m[0x75]-1,(room['level'],phase,blob[phase],m[0x75])
    checks+=1
  for v in room['variants']:
   idx=v['variant'];pack=blob[512+idx*size:512+(idx+1)*size]
   assert hashlib.sha256(pack).hexdigest()==v['sha256']
   assert int.from_bytes(blob[256+idx*2:258+idx*2],'little')==v['crc']
   assert pack[15808+v['exit_slot']]==16
 result=dict(passed=True,selector_cases=checks,rooms=len(meta['levels']),variants=sum(r['count'] for r in meta['levels']),scope='Original $83bd selection against unseeded directories with runtime seed indexing, all256 native boundary phases in every randomized-exit room; complete pack hashes, CRC directory and retained exit records.')
 (ROOT/'build/exit2842-reference.json').write_text(json.dumps(result,indent=2)+'\n');print(result)
if __name__=='__main__':main()
