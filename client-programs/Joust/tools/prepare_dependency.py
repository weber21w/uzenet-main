"""Prepare the single Joust data dependency for packrom; build intermediates only."""
import argparse,struct,zlib
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('pack',type=Path);p.add_argument('output',type=Path);p.add_argument('--info',type=Path,required=True);p.add_argument('--properties-out',type=Path,required=True);a=p.parse_args()
pack=a.pack.read_bytes()
assert pack[:8] in (b'JOUST4\0\2',b'JOUST4\0\3')
assert len(pack)==struct.unpack_from('<I',pack,12)[0]<=131072
assert zlib.crc32(pack[32:])==struct.unpack_from('<I',pack,16)[0]
save_offset=(61952+len(pack)+511)&~511
payload=bytearray(pack);payload.extend(b'\xff'*(save_offset-61952-len(payload)))
def crc16(data):
 crc=0
 for value in data:
  crc^=value<<8
  for _ in range(8):crc=((crc<<1)^0x1021 if crc&0x8000 else crc<<1)&65535
 return crc
for difficulty in range(4):
 scores=bytes(30);sector=b'JOUSTHS'+bytes([difficulty])+scores+struct.pack('<H',crc16(scores))
 payload.extend(sector+b'\xff'*(512-len(sector)))
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(payload)
assert not any(line.startswith('dependency=') for line in a.info.read_text().splitlines())
a.properties_out.write_text(a.info.read_text().rstrip()+'\ndependency='+str(a.output)+'\n')
print(f'Prepared packrom dependency: {len(payload)} bytes; score sectors at {save_offset}; distribute only the .uze')
