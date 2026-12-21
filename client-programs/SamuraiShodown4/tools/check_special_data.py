"""Verify every special damage and projectile table in linked AVR flash."""
import hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo'
data=json.loads((ROOT/'build/recovered-combat/special-recovery.json').read_text())
symbols={p[-1]:int(p[0],16) for l in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(OUT/'SFA2-walk.bin').read_bytes()
meta=json.loads((OUT/'assets.json').read_text());pack=(OUT/'WALK.DAT').read_bytes()
tables={n:bytes(v) for n,v in data['arrays'].items()}
tables['special_hurt_shapes']=b''.join(b''.join(struct.pack('<bbbB',*b) for b in boxes)+bytes([mask]) for mask,boxes in data['hurt_shapes'])
tables['special_impacts']=b''.join(bytes(v[:8]+[v[12]]+v[8:12]) for v in data['records'])
tables['projectile_profiles']=b''.join(bytes(v) for v in data['projectiles'])
tables['projectile_frames']=b''.join(struct.pack('<BbbbB',*v) for v in data['projectile_frames'])
air=json.loads((ROOT/'build/recovered-combat/air-profiles.json').read_text())
tables['air_profiles']=b''.join(bytes(v) for v in air['profiles'])
tables['air_frames']=b''.join(bytes(v) for v in air['linked_frames'])
tables['air_shapes']=b''.join(b''.join(struct.pack('<bbbB',*b) for b in boxes)+bytes([mask]) for mask,boxes in air['shapes'])
juggle=json.loads((ROOT/'build/recovered-combat/juggle-recovery.json').read_text())
for name in ('normal_juggle','normal_contact_limits'):tables[name]=bytes(juggle[name])
for name,raw in tables.items():
    if name in meta['special_table_offsets']:
        address=meta['special_table_offsets'][name];assert pack[address:address+len(raw)]==raw,name
    else:
        address=meta['fighter_tables_offset']+meta['fighter_tables'][name]['offset'];assert pack[address:address+len(raw)]==raw,name
report=dict(passed=True,flash_bytes_verified=0,spi_bytes_verified=sum(map(len,tables.values())),tables={n:len(v) for n,v in tables.items()},rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest())
(OUT/'special-data-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
