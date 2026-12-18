"""Generate native blocked-strike damage from controller-driven queue captures."""
import hashlib,json
from pathlib import Path
from capture_reference import EXPECTED

def generate(out):
    out=Path(out)
    paths=[out/(n+'-reference.json') for n in ('native-damage-queues','native-close-damage-queues')]
    regular,close=[json.loads(p.read_text()) for p in paths]
    assert len(regular['cases'])==364 and len(close['cases'])==84
    for source in (regular,close):
        assert source['source_sha256']==EXPECTED
        assert all(p['sha256']==EXPECTED and not p.get('rom_patches') for p in source['provenance'])
    attacks=('hp','lp','hk','lk','uppercut','roundhouse','crouch-hk','crouch-lk')
    rows=[]
    for f in range(7):
        row=[]
        for attack in attacks:
            c=next(c for c in regular['cases'] if (c['fighter'],c['attack'],c['mode'],c['initial_hp'])==(f,attack,'block',120))
            # Cage's crouching HK is an unblockable groin punch; it never
            # enters the blocked-strike path and has no measured chip value.
            assert c['contact'] is not None or (f==0 and attack=='crouch-hk')
            row.append(c['damage'])
        for attack in ('close-hp','close-lk'):
            c=next(c for c in close['cases'] if (c['fighter'],c['attack'],c['mode'],c['initial_hp'])==(f,attack,'block',120))
            assert c['contact'] is not None
            row.append(c['damage'])
        assert all(0<=n<16 for n in row);rows.append(row)
    packed=[[a|(b<<4) for a,b in zip(row[::2],row[1::2])] for row in rows]
    (out/'damage_queue_assets.h').write_text('static const u8 mk_native_strike_chip[7][5] PROGMEM={'+','.join('{'+','.join(map(str,row))+'}' for row in packed)+'};\n')
    rules=dict(source_sha256=EXPECTED,references=[dict(file=p.name,sha256=hashlib.sha256(p.read_bytes()).hexdigest()) for p in paths],
               blocked_strike_native_hp=rows,packed_nibbles=packed,pending_state_bytes=4,snapshot_bytes=209,
               scope='Native queue totals and independent drain semantics; wider video-field scheduler stalls remain separate.')
    (out/'damage-queue-rules.json').write_text(json.dumps(rules,indent=2))

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
