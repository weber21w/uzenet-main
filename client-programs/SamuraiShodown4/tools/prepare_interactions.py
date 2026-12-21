"""Collect original throw/dizzy scripts and stable pose extraction plans.

Only source evidence and extraction plans are written here. Existing pose IDs
are retained by the later importer so combat records stay valid.
"""
import csv, json, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ROSTER=[('ryu',0),('ken',1),('sagat',11),('charlie',3),('chun-li',4),('gen',17),('guy',7),('dan',12),('m-bison',10),('birdie',8),('akuma',2),('zangief',16),('dhalsim',15)]
ROM=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
from final_roster import ROSTER as FINAL_ROSTER
ROSTER += FINAL_ROSTER
def word(b,p):return int.from_bytes(b[p:p+2],'little')

def collect():
    target=ROOT/'build/recovered-combat/interaction-source.json'
    result=json.loads(target.read_text()) if target.exists() else {}
    for name,c in ROSTER:
        if '--fighter' in sys.argv and name!=sys.argv[sys.argv.index('--fighter')+1]:continue
        folder=ROOT/'build/reference-timing'/('throw-'+name)
        rows=[(int(r[0]),bytes.fromhex(r[2])) for r in csv.reader((folder/'motion-steps.csv').open())]
        active={int(r[0]) for r in csv.reader((folder/'motion-frames.csv').open())}
        thrown=[(t,b) for t,b in rows if t>=2420 and b[5]==4]
        # Some throws bypass the ordinary action update hook. Keep the observed
        # scheduler timestamps as evidence instead of silently inventing a rate.
        entry=next((b for t,b in thrown),None)
        if entry is None:raise ValueError((name,'throw did not execute'))
        source=next(p for p in sorted(folder.glob('*.wram')) if int(p.stem)>=2420)
        ram=source.read_bytes();b=ram[0x700:0x800];base=word(b,246);bank=(b[238]-126)*65536
        table=base+word(ROM,0x1f9fbc+c*2);q=base+word(ram,bank+table+52);start=q;dizzy=[]
        for _ in range(64):
            e=list(ram[bank+q:bank+q+4]);dizzy.append(e);q+=4
            if e[1]&128:break
        else:raise ValueError((name,'unterminated dizzy script'))
        poses=sorted({b[33] for t,b in thrown}|{e[2] for e in dizzy})
        result[name]=dict(character=c,threshold=ROM[0x1fa0b8+c],dizzy=dizzy,
                          dizzy_address=start,throw_updates=[[t,b[33],word(b,9),word(b,12)] for t,b in thrown],
                          active_throw_ticks=[t for t,b in thrown if t in active],source=str(source.relative_to(ROOT)))
        (ROOT/f'build/{name}-interaction-poses.txt').write_text(' '.join(map(str,poses)))
        print(name,'throw samples',len(thrown),'active updates',len(result[name]['active_throw_ticks']),'poses',poses)
    target=ROOT/'build/recovered-combat/interaction-source.json'
    target.write_text(json.dumps(result,indent=2))
    return result
if __name__=='__main__':collect()
