"""Check native collision boundaries against the supplied US ROM's tables."""
import ctypes as C
import hashlib
import json
import subprocess
from pathlib import Path
from gameplay_types import Game, Player

R=Path(__file__).resolve().parents[1]
O=R/'build/jungle'

def main():
    rom=(R/'assets/Contra (USA).nes').read_bytes()
    assert hashlib.sha256(rom).hexdigest()=='26541a5550ee22deeb3d5484e4a96130219b58cff74d068fb1eb6567fa5e5519'
    def bank7(address,size):
        offset=16+7*16384+address-0xc000
        return rom[offset:offset+size]
    # Bank7 collision_box_codes_00..04, four bytes per enemy collision code.
    tables=[bank7(a,60) for a in (0xe4f2,0xe52e,0xe56a,0xe5a6,0xe5e2)]
    source=O/'collision-probe.c'
    source.write_text('#define JUNGLE_HOST 1\n#include '+json.dumps(str(R/'src/gameplay.c'))+
        '\nuint8_t ContraCollisionProbe(const JunglePlayer *p,uint16_t x,int16_t y,uint8_t pad,uint8_t code)'+
        '{return player_collision(p,x,y,pad,code);}\n')
    target=O/'collision-host.so'
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
        '-I'+str(R/'src'),'-I'+str(O),str(source),'-o',str(target)],check=True)
    lib=C.CDLL(str(target))
    lib.ContraCollisionProbe.argtypes=[C.POINTER(Player),C.c_uint16,C.c_int16,C.c_uint8,C.c_uint8]
    lib.JungleGameTickPair.argtypes=[C.c_uint8,C.c_uint8]
    g=Game.in_dll(lib,'jungle_game')
    comparisons=0
    for native_code,nes_code in enumerate((0,2,5)):
        for pose in range(4):
            top,left,height,width=tables[pose][nes_code*4:nes_code*4+4]
            top=top-256 if top&128 else top
            left=left-256 if left&128 else left
            p=Player();p.water=0x17 if pose==0 else 0;p.jump=int(pose==1)
            pad=4 if pose==2 else 0
            for dx in range(-22,23):
                for dy in range(-25,45):
                    p.x=128+dx;p.y=100+dy
                    expected=left<=dx<left+width and top<=dy<top+height
                    assert bool(lib.ContraCollisionProbe(C.byref(p),128,100,pad,native_code))==expected,(nes_code,pose,dx,dy)
                    comparisons+=1
            p.x=128;p.y=100;p.state=1
            assert not lib.ContraCollisionProbe(C.byref(p),128,100,pad,native_code)
            p.state=0;p.water=0x17
            assert not lib.ContraCollisionProbe(C.byref(p),128,100,4,native_code)
    # Run the real bullet path, including the 6502 carry inherited by SBC X.
    bullet_comparisons=0
    for nes_code in (0,2):
        top,left,height,width=tables[4][nes_code*4:nes_code*4+4]
        for dx in range(-13,14):
            for dy in range(-20,21):
                lib.JungleGameStart(1);g.player.state=2
                e=g.enemies[0];e.state=1;e.x=128;e.y=100
                if nes_code==2:e.attributes=208;e.turns=128;e.frame=100
                b=g.bullets[0];b.active=1;b.x=128+dx;b.y=100+dy
                # Outdoors the Y subtraction inherits a clear carry too.
                delta_y=(b.y-((100+top)&255)-1)&255
                expected=delta_y<height and ((b.x-((128+left)&255)-1)&255)<width
                lib.JungleGameTickPair(0,0)
                assert bool(b.active==3)==expected,('Bullet',nes_code,dx,dy)
                bullet_comparisons+=1
    lib.JungleGameStart(1);g.player.state=2
    e=g.enemies[0];e.state=1;e.x=128;e.y=100
    b=g.bullets[0];b.active=1;b.x=128;b.y=95
    lib.JungleGameTickPair(0,0)
    assert b.active==3 and b.vx==6
    for _ in range(5):
        lib.JungleGameTickPair(0,0);assert b.active==3
    lib.JungleGameTickPair(0,0);assert not b.active
    report=dict(passed=True,reference='Unmodified US ROM bank7 collision tables and 6502 SBC carry',
        collision_slot_retention_fields=6,
        player_boundary_points=comparisons,bullet_boundary_points=bullet_comparisons,
        poses=['water','jump','prone','standing'],enemy_collision_codes=[0,2,5],
        gameplay_source_sha256=hashlib.sha256((R/'src/gameplay.c').read_bytes()).hexdigest())
    (O/'collision-core-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
