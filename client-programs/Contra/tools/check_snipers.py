"""Compare native sniper state against original-ROM controlled RAM fixtures."""
import ctypes as C,hashlib,json,subprocess
from pathlib import Path
from gameplay_types import Game,Player,Bullet

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle'

def verify(lib,game):
    subprocess.run(['python3',str(ROOT/'tools/capture_sniper_reference.py')],check=True)
    trace=OUT/'sniper-reference/trace.json'
    rows=json.loads(trace.read_text());results=[]
    for kind in range(3):
        lib.JungleGameInit();game.event=3;game.sniper_event=7;game.generation=255
        e=game.enemies[0];e.state=1;e.x=192;e.y=160;e.attributes=128|kind;e.vx=-256
        shots=[];frames=[];collision_windows=set()
        for row in [v for v in rows if v['type']==kind]:
            game.camera=0;game.player=Player()
            game.player.x=row['px'];game.player.y=row['py'];game.player.invincible=255
            for i in range(14):game.bullets[i]=Bullet()
            lib.JungleGameTick(0)
            actual=(e.turns+1,e.x,e.y,e.frame,e.timer,bool(e.attributes&64))
            expected=(row['routine'],row['x'],row['y'],row['frame'],
                      row['attack'] if e.turns==2 else row['delay'],not bool(row['width']&128))
            assert actual==expected,('Sniper state',kind,row['field'],actual,expected)
            bullets=[dict(vx=b.vx,vy=b.vy) for b in game.bullets if b.active==2]
            assert bullets==row['bullets'],('Sniper shots',kind,row['field'],bullets,row['bullets'])
            if bullets:shots.append(dict(field=row['field'],**bullets[0]))
            frames.append(e.frame);collision_windows.add(bool(e.attributes&64))
        assert shots and (kind==0 or collision_windows=={False,True})
        results.append(dict(type=kind,fields=len(frames),shots=shots,frames=sorted(set(frames))))
    # The two owners have independent limits: a full enemy pool must not
    # prevent four player shots, and neither side may overwrite the other.
    lib.JungleGameInit();game.event=3;game.sniper_event=7
    game.player.invincible=255;game.player.x=48;game.player.y=100
    for b in game.bullets[10:]:b.active=2;b.x=200;b.y=100
    for _ in range(4):lib.JungleGameTick(0);lib.JungleGameTick(64)
    assert game.shots==4 and sum(b.active==1 for b in game.bullets)==4
    assert sum(b.active==2 for b in game.bullets)==4
    report=dict(passed=True,reference='Unmodified US ROM code in controlled FCEUX RAM fixtures; player/scroll/other actors held at routine boundaries',
                trace_sha256=hashlib.sha256(trace.read_bytes()).hexdigest(),fields_compared=len(rows),
                types=results,independent_four_shot_pools=True,full_game_parity=False)
    (OUT/'sniper-core-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    return report

def main():
    target=OUT/'sniper-host.so'
    subprocess.run(['cc','-std=c99','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-DJUNGLE_HOST',
                    '-I'+str(ROOT/'src'),'-I'+str(OUT),str(ROOT/'src/gameplay.c'),'-o',str(target)],check=True)
    lib=C.CDLL(str(target));lib.JungleGameTick.argtypes=[C.c_uint8]
    report=verify(lib,Game.in_dll(lib,'jungle_game'))
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
