"""Check spread vectors against ROM tables and lock the movie's gun survival."""
import csv, ctypes as C, hashlib, json, subprocess
from pathlib import Path
from gameplay_types import Game
from compare_enemies import feed,ram_of

R=Path(__file__).resolve().parents[1];O=R/'build/jungle'


def main():
    rom=(R/'assets/Contra (USA).nes').read_bytes()
    assert hashlib.sha256(rom).hexdigest()=='26541a5550ee22deeb3d5484e4a96130219b58cff74d068fb1eb6567fa5e5519'
    def bank6(address,n):
        start=16+6*16384+address-0x8000
        return rom[start:start+n]
    def velocity(address,index):
        return int.from_bytes(bank6(address+index*2,2),'little',signed=True)
    aims=bank6(0xb891,12);fans=bank6(0xb89d,5)
    assert list(aims)==[0,4,8,12,8,24,20,24,28,0,0,16]
    source=O/'spread-probe.c'
    source.write_text('#define JUNGLE_HOST 1\n#include '+json.dumps(str(R/'src/gameplay.c'))+
        '\nint16_t SpreadComponentProbe(uint8_t a,uint8_t r){return spread_component(a,r);}'
        '\nuint8_t SpreadFireProbe(uint8_t seat){return fire_bullet(seat?&jungle_game.player2:&jungle_game.player);}\n')
    target=O/'spread-fixes-host.so'
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
        '-I'+str(R/'src'),'-I'+str(O),str(source),'-o',str(target)],check=True)
    lib=C.CDLL(str(target));g=Game.in_dll(lib,'jungle_game')
    lib.SpreadComponentProbe.argtypes=[C.c_uint8,C.c_uint8]
    lib.SpreadComponentProbe.restype=C.c_int16
    lib.JungleGameTickPair.argtypes=[C.c_uint8,C.c_uint8]
    component_checks=0;shot_checks=0
    for rapid in (0,1):
        xa=0xb90a if rapid else 0xb8ba;ya=0xb8fa if rapid else 0xb8aa
        for angle in range(64):
            assert lib.SpreadComponentProbe(angle,rapid)==velocity(xa,angle&31)
            component_checks+=1
        for players,seat in ((1,0),(2,0),(2,1)):
            for jump in (0,1):
                for aim in range(12):
                    lib.JungleGameStart(players);p=g.player2 if seat else g.player
                    p.x=512;p.y=100;p.weapon=3;p.rapid=rapid;p.jump=jump;p.aim=aim
                    for b in g.bullets[10:]:b.active=2
                    assert lib.SpreadFireProbe(seat)==5
                    direction=11 if jump and aim in (4,5) else aim
                    for i,b in enumerate(g.bullets[seat*5:seat*5+5]):
                        angle=(aims[direction]+fans[i])&31
                        assert (b.vx,b.vy)==(velocity(xa,angle),velocity(ya,angle)),(players,seat,jump,aim,i)
                        assert b.active==129
                        shot_checks+=1
                    assert all(b.active==2 for b in g.bullets[10:])
    lib.JungleGameStart(1);g.player.weapon=3
    assert lib.SpreadFireProbe(0)==lib.SpreadFireProbe(0)==5
    assert lib.SpreadFireProbe(0)==0 and all(b.active for b in g.bullets[:10])
    lib.JungleGameStart(2);g.player.weapon=g.player2.weapon=3
    assert lib.SpreadFireProbe(0)==5 and lib.SpreadFireProbe(0)==0
    assert lib.SpreadFireProbe(1)==5 and lib.SpreadFireProbe(1)==0
    lib.JungleGameStart(1);g.player.weapon=1
    assert all(lib.SpreadFireProbe(0)==1 for _ in range(6)) and not lib.SpreadFireProbe(0)
    rows=[{k:int(v) for k,v in row.items()} for row in csv.DictReader((O/'movie-test/nes-trace.csv').open())]
    lib.JungleGameStart(1);gun_death=None;matched=0
    trace=ram_of('movie-test')
    for row in rows[696:2836]:
        feed(lib,trace,row['frame'])
        lib.JungleGameTickPair(row['pad0'],row['pad1']);matched+=1
        assert (g.player.x,g.player.y)==(row['screen']*256+row['scroll']+row['x0'],row['y0']),row['frame']
        assert (g.player.state==0)==(row['state0']==1),row['frame']
        assert g.player.weapon|(16 if g.player.rapid else 0)==row['weapon0'],row['frame']
        if gun_death is None and any(e.x==1648 and e.state==3 and e.attributes&176==32 for e in g.enemies):
            gun_death=row['frame']
        if row['frame']==2830:
            assert not g.player.state and not any(e.x==1648 and e.state==1 and e.attributes&176==32 for e in g.enemies)
    assert gun_death is not None and gun_death<2830
    report=dict(passed=True,reference='Unmodified US ROM bank6 spread tables and recorded controller inputs',
        component_checks=component_checks,shot_vector_checks=shot_checks,solo_spread_slots=10,
        co_op_slots_per_seat=5,solo_machine_gun_slots=6,
        position_life_inventory_frames=matched,last_matching_inventory_frame=2835,
        prevented_early_death_frame=2830,rotating_gun_destroyed_frame=gun_death,
        gameplay_source_sha256=hashlib.sha256((R/'src/gameplay.c').read_bytes()).hexdigest())
    (O/'spread-core-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
