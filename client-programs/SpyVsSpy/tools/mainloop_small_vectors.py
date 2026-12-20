"""Cache original-derived inputs; expected outputs still execute the 6502 ROM."""
import base64
from hashlib import sha256
import json
from pathlib import Path
import sys
from mainloop_vectors import cases
from rom import ROOT,Rom,source_rom,write_if_changed

def h(p):return sha256(Path(p).read_bytes()).hexdigest()

def encoded(rows):
    return b''.join(label.encode()+b'\0'+bytes([kind,actor,arg])+before+video+pads+bytes([seed])
        for label,kind,actor,arg,before,video,pads,seed in rows)

def load(directory):
    from py65.devices.mpu6502 import MPU
    directory=Path(directory);meta=directory/'vectors.json';data=directory/'vectors-data.json'
    files=[source_rom(),Path(sys.modules[MPU.__module__].__file__).resolve(),
        *(ROOT/'tools'/p for p in ('mainloop_small_vectors.py','mainloop_vectors.py','mainloop_oracle.py',
            'runtime_reference.py','check_graphics.py','check_ppu.py','rom.py'))]
    bindings={str(p):h(p) for p in files};valid=False
    if meta.exists() and data.exists():
        r=json.loads(meta.read_text());valid=r['bindings']==bindings and r['data_sha256']==h(data)
    if valid:
        rows=[(label,kind,actor,arg,base64.b64decode(before,validate=True),base64.b64decode(video,validate=True),
            base64.b64decode(pads,validate=True),seed) for label,kind,actor,arg,before,video,pads,seed in json.loads(data.read_text())]
    else:
        rows=cases(Rom.read(source_rom()))
        raw=[[label,kind,actor,arg,*(base64.b64encode(v).decode() for v in (before,video,pads)),seed]
            for label,kind,actor,arg,before,video,pads,seed in rows]
        write_if_changed(data,json.dumps(raw,separators=(',',':'))+'\n')
        r=dict(bindings=bindings,data_sha256=h(data),vectors_sha256=sha256(encoded(rows)).hexdigest(),cases=len(rows))
        write_if_changed(meta,json.dumps(r,indent=2)+'\n')
    baseline=json.loads((ROOT/'data/tests/mainloop-late/report.json').read_text())
    assert len(rows)==r['cases']==baseline['cases']==1075
    assert sha256(encoded(rows)).hexdigest()==r['vectors_sha256']==baseline['vectors_sha256']
    return rows
