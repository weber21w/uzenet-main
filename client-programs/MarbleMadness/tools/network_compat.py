"""Bind strict Uzenet matchmaking to this campaign's actual deterministic inputs."""
from pathlib import Path
import hashlib
ROOT=Path(__file__).resolve().parents[1]
def generate():
 h=hashlib.sha256(b'MMMV0001:canonical352:strict-grants:course-loader-v2\0')
 files=[p for p in (ROOT/'simulation').iterdir()if p.suffix in('.c','.h','.S','.inc')]
 files += [p for p in (ROOT/'network').iterdir()if p.name!='compat.h'and p.suffix in('.c','.h','.S','.inc')]
 files += [ROOT/'assets/MMASSETS.DAT',*[p for p in (ROOT/'generated').rglob('*')if p.suffix in('.h','.inc','.c')]]
 for p in sorted(files):
  n=str(p.relative_to(ROOT)).encode();b=p.read_bytes();h.update(n+b'\0'+len(b).to_bytes(4,'little')+b)
 text='#pragma once\n#define MM_NET_GAME_ID "MMMV0001"\n#define MM_NET_SNAPSHOT_CORE_BYTES 131\n#define MM_NET_COMPAT 0x'+h.hexdigest()[:8]+'UL\n'
 target=ROOT/'network/compat.h'
 if not target.exists()or target.read_text()!=text:target.write_text(text)
if __name__=='__main__':generate()
