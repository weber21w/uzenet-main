"""Lock test2's bridge, swimming and first-soldier cases to NES playback."""
import csv,ctypes as C,hashlib,json,subprocess
from pathlib import Path
from gameplay_types import Game
R=Path(__file__).resolve().parents[1];O=R/'build/jungle';D=O/'movie-test2'

def main():
    cap=json.loads((D/'capture.json').read_text())
    assert hashlib.sha256((D/'nes-trace.csv').read_bytes()).hexdigest()==cap['trace_sha256']
    rows=[{k:int(v) for k,v in r.items()} for r in csv.DictReader((D/'nes-trace.csv').open())]
    ram_file=D/'jungle-ram.bin'
    if not ram_file.exists():ram_file=D/'nes-ram-1540.bin'
    ram=ram_file.read_bytes();target=O/'test2-fixes-host.so'
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-DJUNGLE_HOST',
        '-I'+str(R/'src'),'-I'+str(O),str(R/'src/gameplay.c'),'-o',str(target)],check=True)
    lib=C.CDLL(str(target));lib.JungleGameTickPair.argtypes=[C.c_uint8,C.c_uint8];g=Game.in_dll(lib,'jungle_game')
    counts=[];witnesses=[]
    for index,end in enumerate((2883,15814,19846)):
        segment=cap['jungle_segments'][index];lib.JungleGameStart(1);count=0
        for r in rows[segment['native_start_frame']:end]:
            lib.JungleGameTickPair(r['pad0'],r['pad1']);f=r['frame'];count+=1
            expected=(r['screen']*256+r['scroll']+r['x0'],r['y0'])
            assert (g.player.x,g.player.y)==expected,('Position',index,f,g.player.x,g.player.y,expected)
            assert (g.player.state==0)==(r['state0']==1),('Life',index,f)
            assert (g.player.weapon|(16 if g.player.rapid else 0))==r['weapon0'],('Inventory',index,f)
            if f in (2470,14161,14746,14759,19620):
                b=ram[(f-1540)*2048:(f-1539)*2048]
                recoil=not g.player.water or g.player.water&12==4  # see check_movie_fixes.py
                timer=max(g.player.timer-1,0) if recoil else g.player.timer
                assert (g.player.jump,g.player.edge,g.player.water,timer)==(b[0xa0],b[0xa4],b[0xb2],b[0xce if recoil else 0xcc]),('Pose',f)
                witnesses.append(dict(movie_frame=f,x=g.player.x,y=g.player.y,alive=not g.player.state,water=g.player.water,timer=g.player.timer))
        counts.append(count)
    report=dict(passed=True,movie_sha256=cap['movie_sha256'],reference='Unmodified US NSV controller trace and RAM snapshots',
        consecutive_position_inventory_life_frames=counts,witnesses=witnesses,
        gameplay_source_sha256=hashlib.sha256((R/'src/gameplay.c').read_bytes()).hexdigest())
    (O/'test2-fix-core-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()
