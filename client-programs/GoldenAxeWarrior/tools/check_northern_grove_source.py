"""Verify genuine northern travel and the original type-44 skeleton states."""
from extract_game import outer_routes
from rom_machine import SmsProbe
from check_loot_source import call
from check_river_grove_source import place,run


def check():
    outer_routes()
    for name,x,y,button,target in [('rocky-pass',112,24,1,101),('northern-grove',112,152,2,117)]:
        p=SmsProbe.load(name);place(p,x,y);run(p,button,40);run(p,0,100)
        assert p.mem[0xc0b9]==target and p.mem[0xc040]==0,(name,p.mem[0xc0b9])
    p=SmsProbe.load('northern-grove')
    assert p.mem[0xc065]==0x82
    assert list(p.mem[0xc600:0xc780:48])==[44,44,41,41,0,0,0,0]
    assert list(p.mem[0xc618:0xc798:48])==[6,6,8,8,0,0,0,0]
    layout=bytes(p.mem[0xd600:0xdca0]);run(p,0,100)
    assert bytes(p.mem[0xd600:0xdca0])==layout
    p.write(0xffff,2);p.cpu.ix=0xc600;p.write(0xc60b,3);call(p,0x894e)
    assert p.mem[0xc60d]==5 and p.mem[0xc60c]==2
    for direction in range(4):
        p.write(0xc60a,direction);p.cpu.hl=0x85ea;call(p,0x48d0)
        vx=int.from_bytes(p.mem[0xc616:0xc618],'little',signed=True)
        vy=int.from_bytes(p.mem[0xc614:0xc616],'little',signed=True)
        assert p.mem[0xc604]==8
        assert (vx,vy)==[(0,-256),(0,256),(-256,0),(256,0)][direction]
    cases=[]
    for direction in range(4):
        for random in range(16):
            p=SmsProbe.load('northern-grove');p.rom=bytearray(p.rom)
            at=2*0x4000+0x898a-0x8000
            assert p.rom[at:at+2]==b'\xed\x5f'
            p.rom[at:at+2]=bytes([0x3e,random]);p.write(0xffff,2)
            for offset,value in [(1,8),(4,0),(10,direction),(17,112),(19,136),(8,0x80),(9,0x87)]:p.write(0xc600+offset,value)
            p.cpu.ix=0xc600;call(p,0x897a)
            state=6 if direction>=2 or 4<=random<14 else 4 if random<4 else 10
            assert p.mem[0xc601]==state,(direction,random,p.mem[0xc601])
            assert p.mem[0xc604]==(64 if state==10 else 0)
            if state==10:
                assert bytes(p.mem[0xc608:0xc60a])==b'\xaa\x87'
                assert not any(p.mem[0xc614:0xc618])
                p.write(0xc604,1);call(p,0x89c2);assert p.mem[0xc601]==10
                p.write(0xc604,0);call(p,0x89c2);assert p.mem[0xc601]==4
            cases.extend((direction,random,{4:0,6:1,10:3}[state],64 if state==10 else 8 if state==6 else 0))
    from build import BUILD
    (BUILD/'skeleton_reference.bin').write_bytes(bytes(cases))
    p=SmsProbe.load('northern-grove');seen=set()
    for _ in range(2500):
        p.write(0xc305,255);p.frame(0)
        state=p.mem[0xc601]
        if state not in (4,6,8,10):continue
        assert p.mem[0xc61c]==5
        assert p.mem[0xc61b]==(5 if state==10 else 0)
        seen.add(state)
    assert seen=={4,6,8,10},seen
    actor=bytes(p.mem[0xc600:0xc630])
    for at in range(0xc600,0xc900):p.write(at,0)
    for offset,value in enumerate(actor):p.write(0xc600+offset,value)
    for _ in range(12):
        for offset,value in [(17,112),(19,136),(4,64),(1,10)]:p.write(0xc600+offset,value)
        place(p,136,112);p.write(0xc305,0);p.frame(0)
        if p.mem[0xc318]!=24:break
    assert p.mem[0xc318]==20,p.mem[0xc318]
    print('PASS SMS northern grove: real return travel, four original monsters, skeleton 1px motion/8-field segments, all 64 turn/continue/rest choices, 64-field rest, rest-only axe vulnerability and four actual contact damage')


if __name__=='__main__':check()
