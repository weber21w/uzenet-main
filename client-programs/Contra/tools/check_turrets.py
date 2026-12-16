"""Compare Jungle red turrets with original-ROM execution and PPU frames."""
import ctypes as C,hashlib,json,subprocess
from pathlib import Path
from gameplay_types import Game,Player,Bullet
from check_guns import art_checks

ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/jungle'

def main():
    (OUT/'turret-core-checks.json').unlink(missing_ok=True)
    subprocess.run(['python3',str(ROOT/'tools/capture_turret_reference.py')],check=True)
    target=OUT/'turret-host.so'
    subprocess.run(['cc','-std=c99','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-DJUNGLE_HOST',
                    '-I'+str(ROOT/'src'),'-I'+str(OUT),str(ROOT/'src/gameplay.c'),'-o',str(target)],check=True)
    lib=C.CDLL(str(target));lib.JungleGameTick.argtypes=[C.c_uint8]
    g=Game.in_dll(lib,'jungle_game');trace=OUT/'turret-reference/trace.json'
    rows=json.loads(trace.read_text());types=[]
    for kind in range(2):
        lib.JungleGameInit();g.extra_event=10;g.event=3;g.sniper_event=7;g.gun_event=5;g.turret_event=3
        e=g.enemies[0];e.x=192;e.y=160;e.state=1;e.vy=8;e.frame=22+kind;e.attributes=16|kind
        shots=[];aims=set()
        for r in [v for v in rows if v['type']==kind]:
            g.camera=0;g.player=Player();g.player.x=r['px'];g.player.y=r['py'];g.player.invincible=255
            g.player.jump=0x81;g.player.vy=-35
            for i in range(14):g.bullets[i]=Bullet()
            if r['field']==901:e.x=40
            lib.JungleGameTick(0)
            if not r['routine']:
                assert e.state==0;continue
            actual=(e.turns+1,e.x,e.y,e.vx&255,e.timer,e.yf,e.xf,bool(e.attributes&64),e.frame)
            expected=(r['routine'],r['x'],r['y'],r['frame'],r['delay'],r['attack'],r['aim'],not bool(r['width']&128),r['tile'])
            assert actual==expected,('Turret state',kind,r['field'],actual,expected)
            # Retraction reuses the packed counter bytes; the NES never
            # consults its old burst counter again after leaving active state.
            if e.turns<4:assert ((e.vx>>8)&255)==r['burst'],('Active burst',kind,r['field'])
            bullets=[dict(vx=b.vx,vy=b.vy) for b in g.bullets if b.active==2]
            assert bullets==r['bullets'],('Turret shots',kind,r['field'],bullets,r['bullets'])
            if bullets:shots.append(dict(field=r['field'],**bullets[0]))
            assert 6<=e.xf<=8
            aims.add(e.xf)
        assert shots and aims=={6,7,8}
        assert not any(451<=s['field']<=900 for s in shots),'Turret fired outside its range'
        types.append(dict(type=kind,fields=912,shots=shots,aims=sorted(aims),shutdown=True,firing_range=True))
    report=dict(passed=True,reference='Unmodified US ROM code in controlled FCEUX RAM fixtures; first playthrough, free projectile slots and graphics queue',
                fields_compared=len(rows),trace_sha256=hashlib.sha256(trace.read_bytes()).hexdigest(),types=types,
                graphics=art_checks('turret-reference',(17,18,19,20,21,22,23,24),'turret_events',22),full_game_parity=False)
    (OUT/'turret-core-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
