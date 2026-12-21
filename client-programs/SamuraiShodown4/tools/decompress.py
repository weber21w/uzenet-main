"""Export ROM streams using the pinned USA map and S-DD1 decoder."""
import hashlib
import json
import sys
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
VENDOR=ROOT/'tools/vendor/sfa2-nochip'
sys.path[:0]=[str(VENDOR),str(VENDOR/'snes-sdd1-python')]
from usastreams import TAGGED
from sdd1.decoder import decompress

rom=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
assert hashlib.sha256(rom).hexdigest()=='910a29f834199c63c22beddc749baba746da9922196a553255deade59f4fc127'
out=ROOT/'build/streams';out.mkdir(parents=True,exist_ok=True)
records=[]
for source,length in TAGGED:
    result=decompress(rom,source,length)
    data=bytes(result.data)
    assert len(data)==length
    (out/f'{source:06x}.bin').write_bytes(data)
    records.append(dict(source=source,bytes=length,consumed=result.end-source,sha256=hashlib.sha256(data).hexdigest()))
(out/'manifest.json').write_text(json.dumps(records,indent=2))
print(json.dumps(dict(streams=len(records),decoded_bytes=sum(r['bytes'] for r in records))))
