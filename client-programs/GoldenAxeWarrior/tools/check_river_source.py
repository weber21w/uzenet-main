"""Execute original river-creature, aimed-projectile and water rules offline."""
from rom_machine import SmsProbe
from check_loot_source import call


def check():
    for direction in range(8):
        p=SmsProbe.load('east-river');p.cpu.ix=0xc780
        for a in range(0xc780,0xc7b0):p.write(a,0)
        dx=(64 if direction&1 else 16)*(-1 if direction&4 else 1)
        dy=(16 if direction&1 else 64)*(1 if direction&2 else -1)
        for a,v in [(0xc780,20),(0xc791,116),(0xc793,128),
                    (0xc313,128+dx),(0xc311,112+dy)]:p.write(a,v)
        call(p,0x3f7d)
        vx=int.from_bytes(p.mem[0xc796:0xc798],'little',signed=True)
        vy=int.from_bytes(p.mem[0xc794:0xc796],'little',signed=True)
        expected_x=(354 if direction&1 else 146)*(-1 if direction&4 else 1)
        expected_y=(146 if direction&1 else 354)*(1 if direction&2 else -1)
        assert (vx,vy)==(expected_x,expected_y),(direction,vx,vy)
        assert p.mem[0xc791]==112 and p.mem[0xc784]==96
        assert p.mem[0xc799]==12 and p.mem[0xc78c]==2 and p.mem[0xc78d]==3
    p=SmsProbe.load('east-river');p.write(0xffff,2);p.cpu.ix=0xc6c0
    p.write(0xc6c4,0);call(p,0x8a4b)
    assert p.mem[0xc6c1]==4 and p.mem[0xc6cd]==12
    p.write(0xc6cb,4);call(p,0x8a68)
    assert p.mem[0xc6c1]==6 and 20 in p.mem[0xc780:0xc900:48]
    p.write(0xc6cb,4);call(p,0x8a94)
    assert p.mem[0xc6c1]==8 and p.mem[0xc6c4]==32
    p.write(0xc6c4,0);call(p,0x8ab6)
    assert p.mem[0xc6c1]==0 and 96<=p.mem[0xc6c4]<=127
    assert bytes(p.mem[0x5871:0x5873])==bytes([87,8])
    for state in (0,2,4,6,8):
        p=SmsProbe.load('east-river')
        for a in range(0xc600,0xc6c0):p.write(a,0)
        for a in range(0xc780,0xc900):p.write(a,0)
        # Reach the phase through its real initialization, which also selects
        # the animation-dependent contact box; a state-byte-only fixture does not.
        for _ in range(600):
            if p.mem[0xc6c1]==state:break
            p.write(0xc305,255);p.frame(0)
        else:raise AssertionError(('Missing source phase',state))
        for a,v in [(0xc313,136),(0xc311,112),(0xc305,0),
                    (0xc6d3,136),(0xc6d1,112),(0xc6c4,100)]:p.write(a,v)
        for _ in range(8):p.frame(0)
        assert p.mem[0xc318]==(12 if state in (4,6) else 24),(state,p.mem[0xc318])
        # The sword approaches from sixteen pixels below the same source actor.
        p.write(0xc313,136);p.write(0xc311,128);p.write(0xc30a,0)
        p.write(0xc305,255);p.write(0xc6d3,136);p.write(0xc6d1,112)
        p.write(0xc6c6,0)
        for frame in range(20):p.frame(32 if frame==0 else 0)
        assert p.mem[0xc6d8]==(10 if state in (4,6) else 12),(state,p.mem[0xc6d8])
    p=SmsProbe.load('east-river')
    for a in range(0xc600,0xc900):p.write(a,0)
    for a,v in [(0xc313,56),(0xc311,112),(0xc305,255)]:p.write(a,v)
    for _ in range(80):p.frame(1)
    assert (p.mem[0xc313],p.mem[0xc311])==(56,88)
    print('PASS SMS source: eight aimed-shot vectors, 12 damage, 96 lifetime, 2/3 animation, surfacing phases, water placement and bank collision')


if __name__=='__main__':check()
