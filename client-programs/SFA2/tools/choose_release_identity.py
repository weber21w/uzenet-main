"""Salt the full-source fingerprint to meet UzeNet's increasing build rule.

The nonce has no linked code or data. Compatibility still hashes every source,
asset byte and profile flag; the complete source snapshot records the nonce.
"""
import argparse,concurrent.futures,json
from pathlib import Path
from network_identity import identity
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--assets',type=Path,required=True);p.add_argument('--minimum',type=int,required=True);p.add_argument('--start',type=int,default=0);p.add_argument('--workers',type=int,default=1);a=p.parse_args()
payload=(a.assets/'SFA2.DAT').read_bytes();target=R/'fifo_display/release_identity.h'
# Cache immutable source bytes while searching; only the build salt changes.
# The successful candidate is checked against a fresh filesystem read below.
records=[(p.relative_to(R/'fifo_display').as_posix(),p.read_bytes())for p in sorted((R/'fifo_display').rglob('*'))if p.is_file()]
index=next(i for i,(name,_)in enumerate(records)if name=='release_identity.h')
assert identity(R,payload,source_records=records)==identity(R,payload)
def candidate(nonce):
 salt='/* Build-only salt for the conservative source/assets fingerprint.\n * UzeNet catalog updates require an increasing unsigned build value. */\n#define SFA2_RELEASE_NONCE '+str(nonce)+'\n'
 snapshot=records.copy();snapshot[index]=('release_identity.h',salt.encode())
 value=identity(R,payload,source_records=snapshot)
 return nonce,salt,value,int.from_bytes(value,'little')
found=None
with concurrent.futures.ThreadPoolExecutor(max_workers=a.workers)as pool:
 for first in range(a.start,100000,128):
  for nonce,salt,value,build in pool.map(candidate,range(first,min(first+128,100000))):
   if build>a.minimum:
    found=nonce,salt,value,build;break
  if found:break
if not found:raise RuntimeError('No increasing release fingerprint found')
nonce,salt,value,build=found
target.write_text(salt);assert identity(R,payload)==value
print(json.dumps(dict(nonce=nonce,build=build,compatibility=list(value))))
