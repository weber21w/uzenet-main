"""Execute the original common monster appearance and protection boundary."""
from rom_machine import SmsProbe
from check_river_grove_source import run


def appearing(kind):
    p=SmsProbe.load('field')
    for at in range(0xc600,0xc900):p.write(at,0)
    p.write(0xc600,kind)
    for _ in range(1024):
        p.write(0xc305,255);p.frame(0)
        if p.mem[0xc601]==2:
            assert bytes(p.mem[0xc608:0xc60a])==b'\xfa\x84',kind
            return p
    raise AssertionError(('No common appearance',kind))


def check():
    for kind in (32,33,35,36,38,39,41,42,43,44):
        p=appearing(kind);anchor=bytes(p.mem[0xc610:0xc614])
        for age in range(48):
            assert p.mem[0xc601]==2 and p.mem[0xc60b]==(age+1)//16,(kind,age)
            assert bytes(p.mem[0xc61b:0xc61d])==b'\0\0',(kind,age,'active collision')
            assert bytes(p.mem[0xc610:0xc614])==anchor
            assert not any(p.mem[0xc780:0xc900:48])
            p.write(0xc305,255);p.frame(0)
        assert p.mem[0xc601]>=4,(kind,'did not become active')
    p=appearing(32);before=bytes(p.mem[0xc608:0xc610]);p.write(0xc606,20);run(p,0,10)
    assert bytes(p.mem[0xc608:0xc610])==before and p.mem[0xc606]==10
    # Real contact and axe updates during the protected phase do no damage.
    hp=p.mem[0xc618]
    for at,value in [(0xc613,136),(0xc611,112),(0xc313,136),(0xc311,112),(0xc305,0),(0xc30a,0)]:p.write(at,value)
    for field in range(8):p.frame(32 if field==0 else 0)
    assert p.mem[0xc318]==24 and p.mem[0xc618]==hp
    for name,kind in [('east-river',46),('sea-coast',51),('north-west-road',58)]:
        p=SmsProbe.load(name);at=next(a for a in range(0xc600,0xc780,48) if p.mem[a]==kind)
        for _ in range(100):
            p.write(0xc305,255);p.frame(0)
            assert bytes(p.mem[at+8:at+10])!=b'\xfa\x84'
    def leaf():
        p=SmsProbe.load('north-west-road')
        for at in range(0xc600,0xc900):p.write(at,0)
        p.write(0xc600,58)
        for _ in range(1024):
            p.write(0xc305,255);p.frame(0)
            if p.mem[0xc601]==2:return p
        raise AssertionError('No leaf startup')
    p=leaf();anchor=bytes(p.mem[0xc610:0xc614])
    for age in range(32):
        assert p.mem[0xc601]==2 and p.mem[0xc604]==31-age
        assert p.mem[0xc60b]==((age+1)//6)%2
        assert bytes(p.mem[0xc610:0xc614])==anchor
        assert bytes(p.mem[0xc608:0xc60a])==b'\xf5\x8a'
        p.write(0xc305,255);p.frame(0)
    assert p.mem[0xc601]==4
    p=leaf();before=bytes(p.mem[0xc604:0xc610]);p.write(0xc606,10);run(p,0,10)
    assert bytes(p.mem[0xc604:0xc610])==before and not p.mem[0xc606]
    # State 2 has collision box IDs, but actual body damage is deferred.
    from check_river_grove_source import place
    p=leaf()
    for _ in range(32):
        p.write(0xc613,136);p.write(0xc611,112);place(p,136,112)
        p.write(0xc305,0);p.frame(0)
        assert p.mem[0xc318]==24
    p=leaf();p.write(0xc613,136);p.write(0xc611,112);place(p,136,136);p.write(0xc30a,0)
    run(p,32,1);run(p,0,7)
    assert p.mem[0xc618]==0
    print('PASS SMS leaf startup: 32 stationary fields, six-field animation, freeze pause, local axe vulnerability and delayed body damage')
    print('PASS SMS appearance: ten normal kinds, 48 protected fields, three sixteen-field poses, static anchor, no firing/contact/axe damage, freeze pause and aquatic/leaf exceptions')


if __name__=='__main__':check()
