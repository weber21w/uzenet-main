"""Verify recovered profile tables in the linked AVR flash image."""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo'
source=json.loads((ROOT/'build/recovered-combat/motion-profiles.json').read_text())
symbols={p[-1]:int(p[0],16) for line in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
meta=json.loads((OUT/'assets.json').read_text());binary=(OUT/'WALK.DAT').read_bytes()
symbols={n:meta['fighter_tables_offset']+v['offset'] for n,v in meta['fighter_tables'].items()}
rom=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
tables={'motion_profiles':b''.join(struct.pack('<HB',*p) for p in source['profiles']),
        'motion_frames':b''.join(struct.pack('<BBbBB',*f) for f in source['frames']),
        'motion_shapes':b''.join(b''.join(struct.pack('<bbbB',*b) for b in boxes)+bytes([mask]) for mask,boxes in source['shapes']),
        'motion_timeouts':rom[0x1ff2e2:0x1ff302]}
for name,data in tables.items():
    address=symbols[name]
    assert binary[address:address+len(data)]==data,name
report=dict(passed=True,spi_bytes_verified=sum(map(len,tables.values())),tables={n:len(d) for n,d in tables.items()},rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest())
(OUT/'motion-data-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
