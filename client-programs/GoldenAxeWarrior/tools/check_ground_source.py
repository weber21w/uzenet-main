"""Execute the original floor-changing enemy and rare-key routines offline."""
from rom_machine import SmsProbe
from check_loot_source import call


def check():
    for choice in (0,3,4,13,14,15):
        p=SmsProbe.load('graveyard-east');p.rom=bytearray(p.rom)
        at=2*0x4000+0x8d7;assert p.rom[at:at+2]==b'\xed\x5f'
        p.rom[at:at+2]=bytes([0x3e,choice]);p.write(0xffff,2);p.cpu.ix=0xc600
        for a,v in [(0xc613,152),(0xc611,128),(0xc60a,1),(0xc604,0),(0xc601,8)]:p.write(a,v)
        before=bytes(p.mem[0xd600:0xdb00]);assert p.mem[0xdc79]==3
        call(p,0x88cd)
        assert p.mem[0xc601]==(4 if choice<4 else 6 if choice<14 else 10)
        if choice>=14:
            assert p.mem[0xdc79]==102 and p.mem[0xc604]==32
            assert all(before[i]==p.mem[0xd600+i] for i in range(1,1280,2))
            p.write(0xc604,0);call(p,0x892b);assert p.mem[0xc604]==16 and p.mem[0xc601]==12
            p.write(0xc604,0);call(p,0x8938);assert p.mem[0xc601]==4
        else:assert p.mem[0xdc79]==3 and before==bytes(p.mem[0xd600:0xdb00])
    for direction in range(4):
        p=SmsProbe.load('graveyard-east');p.write(0xffff,2);p.cpu.ix=0xc600;p.cpu.hl=0x85d9
        p.write(0xc60a,direction);call(p,0x48d0)
        vx=int.from_bytes(p.mem[0xc616:0xc618],'little',signed=True)
        vy=int.from_bytes(p.mem[0xc614:0xc616],'little',signed=True)
        assert p.mem[0xc604]==16 and (vx,vy)==[(0,-128),(0,128),(-128,0),(128,0)][direction]
    for keys in (0,98,99,255):
        p=SmsProbe.load('field');p.mem[0x2add:0x2adf]=b'\x37\xc9';p.cpu.ix=0xc4b0;p.write(0xc0de,keys)
        call(p,0x2a41);assert p.mem[0xc0de]==(keys+1 if keys<99 else keys)
    p=SmsProbe.load('graveyard-east')
    for _ in range(100):p.write(0xc305,255);p.frame(0)
    source=bytes(p.mem[0xc600:0xc630]);assert source[0]==43 and source[24]==14 and source[25]==4
    for a in range(0xc600,0xc900):p.write(a,0)
    for i,v in enumerate(source):p.write(0xc600+i,v)
    for a,v in [(0xc313,136),(0xc311,112),(0xc305,0),(0xc613,136),(0xc611,112),(0xc606,0)]:p.write(a,v)
    for _ in range(8):
        p.frame(0)
        if p.mem[0xc318]!=24:break
    assert p.mem[0xc318]==20
    print('PASS SMS source: floor changes, random thresholds, 32/16 pauses, half-pixel walk, 14 HP/4 contact and key limits')


if __name__=='__main__':check()
