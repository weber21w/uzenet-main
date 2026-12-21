"""Verify the original defeat burst precedes allocation of a real reward."""
from rom_machine import SmsProbe
from check_river_grove_source import run


def check():
    # Control only the source random-byte provider, ensuring a visible horn.
    # The original animation engine, death routine and allocator execute.
    p=SmsProbe.load('field');p.rom=bytearray(p.rom)
    p.rom[0x04e1:0x04e4]=b'\x3e\x20\xc9';p.remap()
    for at in range(0xc4b0,0xc900):p.write(at,0)
    for at,value in [(0xc600,1),(0xc607,32),(0xc611,112),(0xc613,128),(0xc313,40),(0xc311,144)]:p.write(at,value)
    observed=[]
    for field in range(17):
        p.write(0xc305,255);p.frame(0)
        if field<16:
            assert p.mem[0xc600]==1 and not any(p.mem[0xc4b0:0xc600:48])
            assert p.mem[0xc60b]==(field+1)//4
            observed.append(p.mem[0xc60b])
        else:
            assert p.mem[0xc600]==0 and p.mem[0xc4b0]==8
            assert (p.mem[0xc4c3],p.mem[0xc4c1])==(128,112)
    # A natural axe kill switches the original enemy to the same type-1
    # actor. It keeps its anchor and cannot damage the invincible player.
    p=SmsProbe.load('southern-glade');run(p,0,100)
    for i in range(4):p.write(0xc606+i*48,255)
    for at,value in [(0xc618,2),(0xc613,120),(0xc611,80),(0xc313,120),(0xc311,96),(0xc30a,0)]:p.write(at,value)
    for field in range(24):
        p.write(0xc305,255);p.frame(32 if field==0 else 0)
        if p.mem[0xc600]==1:break
    else:raise AssertionError('Original axe did not start the defeat burst')
    assert (p.mem[0xc613],p.mem[0xc611])==(120,80)
    # The original player defeat initializer is distinct from monster bursts.
    from check_loot_source import call
    p=SmsProbe.load('field');p.cpu.ix=0xc300;p.write(0xc301,8);p.write(0xc318,0)
    call(p,0x371d)
    assert p.mem[0xc301]==9 and p.mem[0xc304]==90 and not p.mem[0xc305]
    assert not p.mem[0xc30b] and not any(p.mem[0xc314:0xc318])
    assert p.mem[0xde06]==0x9a and p.mem[0xc01d]==12
    p.write(0xc304,1);call(p,0x3748);assert p.mem[0xc01d]==12
    p.write(0xc304,0);call(p,0x3748);assert p.mem[0xc01d]==20 and not p.mem[0xc303]&1
    # A real fatal projectile reaches that initializer, then selects 8A music
    # only after the countdown has finished and Game Over begins.
    p=SmsProbe.load('field')
    for at in range(0xc4b0,0xc900):p.write(at,0)
    p.write(0xc318,1);p.write(0xc30a,0)
    for off,value in [(0,17),(17,144),(19,136),(10,0)]:p.write(0xc780+off,value)
    for _ in range(60):
        p.frame(0)
        if p.mem[0xc301]==9:break
    else:raise AssertionError('No real player defeat')
    assert not p.mem[0xc318] and p.mem[0xc304] and p.mem[0xc065]==0x84
    for _ in range(140):
        p.frame(0)
        if p.mem[0xc065]==0x8a:break
    else:raise AssertionError('No Game Over music')
    assert not p.mem[0xc304] and p.mem[0xc01d]==20
    print('PASS SMS player defeat: 90-update stationary wait, effect 9A, stopped motion, visible pose, delayed Game Over and music 8A')
    print('PASS SMS defeat: natural axe kill, four four-field burst poses, no early reward, original horn allocated at completion and matching anchor')


if __name__=='__main__':check()
