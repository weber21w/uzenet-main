"""Verify snake movement, contact and projectile metadata in original code."""
from rom_machine import SmsProbe
from check_loot_source import call

def check():
    for kind,table,frames,speed in [(41,0x85d9,16,128),(42,0x85ea,8,256),(58,0x85d9,16,128)]:
        for direction in range(4):
            p=SmsProbe.load('north-woods');p.write(0xffff,2)
            p.cpu.ix=0xc600;p.cpu.hl=table;p.write(0xc60a,direction);call(p,0x48d0)
            vy=int.from_bytes(p.mem[0xc614:0xc616],'little',signed=True)
            vx=int.from_bytes(p.mem[0xc616:0xc618],'little',signed=True)
            assert p.mem[0xc604]==frames
            assert (vx,vy)==[(0,-speed),(0,speed),(-speed,0),(speed,0)][direction]
        p=SmsProbe.load('north-west-road' if kind==58 else 'north-woods')
        for _ in range(200):p.write(0xc305,255);p.frame(0)
        source=next(0xc600+i*48 for i in range(5) if p.mem[0xc600+i*48]==kind)
        actor=bytes(p.mem[source:source+48])
        for a in range(0xc600,0xc900):p.write(a,0)
        for offset,value in enumerate(actor):p.write(0xc600+offset,value)
        for a,v in [(0xc313,136),(0xc311,112),(0xc305,0),(0xc60a,3),(0xc611,112),(0xc613,136),(0xc604,0)]:p.write(a,v)
        for _ in range(8):
            p.frame(0)
            if p.mem[0xc318]!=24:break
        assert p.mem[0xc318]==(16 if kind==41 else 14 if kind==42 else 18)
    p=SmsProbe.load('north-west-road');p.write(0xffff,2);p.cpu.ix=0xc600
    call(p,0x9217);assert p.mem[0xc62c]==32 and p.mem[0xc601]==10
    p.write(0xc60a,3);call(p,0x9247)
    assert p.mem[0xc604]==8 and int.from_bytes(p.mem[0xc616:0xc618],'little')==256
    for direction in range(4):
        p=SmsProbe.load('north-woods')
        for a in range(0xc600,0xc900):p.write(a,0)
        for a,v in [(0xc313,40),(0xc311,144),(0xc780,23),(0xc791,80),(0xc793,128),(0xc78a,direction)]:p.write(a,v)
        p.frame(0)
        vy=int.from_bytes(p.mem[0xc794:0xc796],'little',signed=True)
        vx=int.from_bytes(p.mem[0xc796:0xc798],'little',signed=True)
        assert (vx,vy)==[(0,-448),(0,448),(-448,0),(448,0)][direction]
        assert p.mem[0xc799]==12 and p.mem[0xc78c]==2 and p.mem[0xc78d]==3
    p=SmsProbe.load('field');p.mem[0x2add:0x2adf]=b'\x37\xc9';p.cpu.ix=0xc4b0
    for a in range(0xc600,0xc900):p.write(a,0)
    p.write(0xc600,41);p.write(0xc630,42);p.write(0xc780,23)
    call(p,0x2a11)
    assert p.mem[0xc606]==255 and p.mem[0xc636]==255 and p.mem[0xc786]==0
    print('PASS SMS source: snake speeds/contact, type-23 projectile and 255-field monster-only freeze clock')

if __name__=='__main__':check()
