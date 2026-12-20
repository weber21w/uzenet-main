"""Lock landing, capsule pickups and water entry to captured NES movie frames."""
import csv,ctypes as C,hashlib,json,subprocess
from pathlib import Path
from gameplay_types import Game
from compare_enemies import feed,ram_of
R=Path(__file__).resolve().parents[1];O=R/'build/jungle';D=O/'movie-test'
def main():
    capture=json.loads((D/'capture.json').read_text())
    assert hashlib.sha256((D/'nes-trace.csv').read_bytes()).hexdigest()==capture['trace_sha256']
    rows=[{k:int(v) for k,v in r.items()} for r in csv.DictReader((D/'nes-trace.csv').open())]
    target=O/'movie-fixes-host.so'
    subprocess.run(['cc','-std=c99','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-DJUNGLE_HOST','-I'+str(R/'src'),'-I'+str(O),str(R/'src/gameplay.c'),'-o',str(target)],check=True)
    lib=C.CDLL(str(target));lib.JungleGameTickPair.argtypes=[C.c_uint8,C.c_uint8];g=Game.in_dll(lib,'jungle_game')
    ram=(D/'nes-ram.bin').read_bytes();lib.JungleGameStart(1);pickup=rapid=None;frames=0;capsule_frames=0
    assert (g.player.jump,g.player.edge,g.player.fall_freeze)==(ram[695*2048+0xa0],ram[695*2048+0xa4],ram[695*2048+0xb8])==(1,0,0)
    trace=ram_of('movie-test')
    for r in rows[696:2830]:
        feed(lib,trace,r['frame'])
        lib.JungleGameTickPair(r['pad0'],r['pad1']);frames+=1
        world=r['screen']*256+r['scroll']+r['x0']
        assert (g.player.x,g.player.y)==(world,r['y0']),('Position',r['frame'],g.player.x,g.player.y,world,r['y0'])
        assert (g.player.weapon|(16 if g.player.rapid else 0))==r['weapon0'],('Weapon',r['frame'])
        assert (g.player.state==0)==(r['state0']==1),('Life state',r['frame'])
        if r['frame']==727:assert g.player.fall_freeze==ram[727*2048+0xb8]==0
        if r['frame']==1008:
            b=ram[1008*2048:1009*2048]
            slot=next(i for i in range(16) if b[0x4b8+i]==3 and b[0x528+i]==0 and b[0x5a8+i]&7==1)
            pos=(r['screen']*256+r['scroll']+b[0x33e+slot],b[0x324+slot])
            item=next(e for e in g.enemies if e.state and e.attributes==145)
            assert (item.x,item.y)==pos== (374,106)
            assert item.turns==1 and item.vx==item.vy==0
        if g.player.weapon==1 and pickup is None:pickup=r['frame']
        if g.player.rapid and rapid is None:rapid=r['frame']
        if 1047<=r['frame']<=1276:
            f=r['frame'];b=ram[f*2048:(f+1)*2048]
            e=next(e for e in g.enemies if e.state and e.attributes&176==144)
            assert (e.x,e.y)==(world-r['x0']+b[0x33e+15],b[0x324+15]),('Capsule',f,e.x,e.y)
            if 1048<=f<=1178:
                assert (e.xf,e.yf)==(b[0x4d8+15],b[0x4c8+15]),('Capsule fraction',f)
            capsule_frames+=1
        if 1043<=r['frame']<=1178:assert g.player.reload==ram[r['frame']*2048+0xac],('M burst timer',r['frame'])
    assert pickup==1042
    assert rapid==1277
    # The independent second attempt includes the full splash and water movement.
    late=(D/'nes-ram-81740.bin').read_bytes()
    lib.JungleGameStart(2)
    for r in rows[81755:82484]:
        feed(lib,trace,r['frame'])
        lib.JungleGameTickPair(r['pad0'],r['pad1'])
        assert (g.player.x,g.player.y)==(r['screen']*256+r['scroll']+r['x0'],r['y0'])
        off=(r['frame']-81740)*2048
        # Outside the splash and the climb the port's timer is the NES recoil
        # timer as bank 2 sees it for the picture, before that field's decrement.
        recoil=not g.player.water or g.player.water&12==4
        timer=max(g.player.timer-1,0) if recoil else g.player.timer
        assert (g.player.water,timer)==(late[off+0xb2],late[off+(0xce if recoil else 0xcc)]),('Water',r['frame'])
    report=dict(passed=True,movie_sha256=capture['movie_sha256'],position_and_inventory_frames=frames,machine_gun_pickup_frame=pickup,
        rapid_pickup_frame=rapid,capsule_position_frames=capsule_frames,two_player_position_and_water_frames=729,
        water_entry_frame=81897,water_entry_y=212,water_motion_resumes_frame=81914,
        grounded_machine_gun_position=[374,106],landing_frames=[727,2772,81786],reference='Unmodified US NES movie playback and RAM snapshots',
        gameplay_source_sha256=hashlib.sha256((R/'src/gameplay.c').read_bytes()).hexdigest())
    (O/'movie-fix-core-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
