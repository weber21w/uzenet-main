"""Compare native player motion against an unmodified US NES ROM capture."""
import csv,ctypes as C,json,subprocess
from pathlib import Path
from gameplay_types import Game
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle'

def main():
    subprocess.run(['python3',str(ROOT/'tools/capture_gameplay_reference.py')],check=True)
    target=OUT/'gameplay-host.so'
    subprocess.run(['cc','-std=c99','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-DJUNGLE_HOST','-I'+str(ROOT/'src'),'-I'+str(OUT),str(ROOT/'src/gameplay.c'),'-o',str(target)],check=True)
    lib=C.CDLL(str(target));lib.JungleGameTick.argtypes=[C.c_uint8]
    game=Game.in_dll(lib,'jungle_game');lib.JungleGameInit()
    for _ in range(120):lib.JungleGameTick(0)
    rows=[{k:int(v) for k,v in row.items()} for row in csv.DictReader((OUT/'gameplay-reference/trace.csv').open())]
    names=('x','y','vy','fraction','jump','edge')
    for name in names:assert getattr(game.player,name)==rows[0][name],('Initial spawn',name,getattr(game.player,name),rows[0][name])
    for i,row in enumerate(rows[1:]):
        lib.JungleGameTick(row['pad'])
        for name in names:
            actual=getattr(game.player,name)
            expected=row[name]+(row['scroll'] if name=='x' else 0)
            assert actual==expected,(i,name,actual,expected)
    # Independent input/weapon properties: standard rifle is edge-triggered,
    # capped at four live shots; pause freezes simulation, restart resets it.
    lib.JungleGameInit()
    for _ in range(100):lib.JungleGameTick(0)
    lib.JungleGameTick(64)
    for _ in range(10):lib.JungleGameTick(64)
    assert game.shots==1
    for _ in range(3):lib.JungleGameTick(0);lib.JungleGameTick(64)
    assert game.shots==4 and sum(b.active for b in game.bullets)==4
    lib.JungleGameTick(0);lib.JungleGameTick(64);assert game.shots==4
    lib.JungleGameTick(16);frozen=game.ticks
    for _ in range(20):lib.JungleGameTick(1)
    assert game.ticks==frozen
    lib.JungleGameTick(32)
    assert game.camera==game.shots==game.paused==0 and game.lives==2
    report=dict(passed=True,reference='Unmodified Contra (USA).nes, explicit 60 Hz controller input after menu boot',
                frames_compared=len(rows)-1,fields_compared=list(names),spawn_matches=True,
                coverage=['idle','40-frame walk','stationary jump','moving jump','leftward walk','retained jump coefficient','landing'],
                weapon_checks=['B edge trigger','four shot limit'],pause_restart=True,full_game_parity=False)
    (OUT/'gameplay-core-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
