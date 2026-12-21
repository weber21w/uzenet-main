"""Execute the source type-36 steering, orbit and firing routines."""
import struct
from build import BUILD
from rom_machine import SmsProbe
from check_loot_source import call
from extract_game import outer_routes
from check_river_grove_source import place, run


def signed(v):return v-65536 if v&32768 else v


def check():
    outer_routes()
    p=SmsProbe.load('western-junction');p.write(0xffff,2);a=0xc6c0
    sine=[v-256 if v&128 else v for v in p.mem[0x8000:0x8100]]
    for offset in range(32,48):p.write(a+offset,0)
    for at,value in [(a+19,128),(a+17,80),(a+11,3),(a+4,0),(0xc046,20)]:p.write(at,value)
    p.cpu.ix=a;call(p,0x8601)
    cx=128*256;cy=80*256;vx=vy=radius=timer=0;phase=130
    x=128;y=80;reference=bytearray(b'GAWFLY1\0')
    for frame in range(2048):
        tx=(40,216,136,24)[(frame//97)&3];ty=(40,136,80,24)[(frame//173)&3]
        p.write(0xc313,tx);p.write(0xc311,ty)
        if timer:timer-=1
        p.write(a+4,timer);p.cpu.ix=a;call(p,0x8642)
        vx=(-6 if tx<x else 6)+(vx if abs(vx>>8)<2 else 0)
        if not 32<=cx>>8<224:vx>>=1
        cx=(cx+vx)&65535
        vy=(-6 if ty<y else 6)+(vy if abs(vy>>8)<2 else 0)
        if not 32<=cy>>8<120:vy>>=1
        cy=(cy+vy)&65535
        radius=min(radius+1,16)
        x=((cx>>8)+((sine[(phase+64)&255]*radius)>>7))&255
        y=((cy>>8)+((sine[phase]*min(radius,12))>>7))&255
        phase=(phase+5)&255;direction=(1,2,0,3)[((phase-32)&192)>>6]
        if not timer:timer=128
        actual=(int.from_bytes(p.mem[a+37:a+39],'little'),int.from_bytes(p.mem[a+39:a+41],'little'),
                signed(int.from_bytes(p.mem[a+33:a+35],'little')),signed(int.from_bytes(p.mem[a+35:a+37],'little')),
                p.mem[a+41],p.mem[a+42],p.mem[a+19],p.mem[a+17],p.mem[a+10],p.mem[a+4])
        expected=(cx,cy,vx,vy,phase,radius,x,y,direction,timer)
        assert actual==expected,(frame,actual,expected)
        reference.extend(bytes((tx,ty))+struct.pack('<HHhhBBBBBB',*actual))
    assert 19 in p.mem[0xc780:0xc900:48]
    (BUILD/'fly_reference.bin').write_bytes(reference)
    p=SmsProbe.load('western-junction')
    assert list(p.mem[0xc600:0xc6f0:48])==[33,33,33,33,36]
    assert [p.mem[0xc618+i*48] for i in range(5)]==[10,10,10,10,4]
    for at in range(0xc600,0xc900):p.write(at,0)
    place(p,48,24);run(p,1,40);run(p,0,100);assert p.mem[0xc0b9]==112
    place(p,48,152);run(p,2,40);run(p,0,100);assert p.mem[0xc0b9]==128
    place(p,32,152);run(p,2,40);run(p,0,100);assert p.mem[0xc0b9]==144
    place(p,32,24);run(p,1,40);run(p,0,100);assert p.mem[0xc0b9]==128
    for attack in (False,True):
        p=SmsProbe.load('western-junction');actor=bytes(p.mem[a:a+48])
        for at in range(0xc600,0xc900):p.write(at,0)
        for off,value in enumerate(actor):p.write(a+off,value)
        for at,value in [(a+19,136),(a+17,112),(a+6,255),(0xc313,136),
                         (0xc311,128 if attack else 112),(0xc30a,0),(0xc305,255 if attack else 0)]:p.write(at,value)
        for frame in range(20):p.frame(32 if attack and not frame else 0)
        # Frozen flight does not run the active body's contact update.
        assert (p.mem[a+24] if attack else p.mem[0xc318])==(2 if attack else 24)
    p=SmsProbe.load('western-junction');actor=bytes(p.mem[a:a+48])
    for at in range(0xc600,0xc900):p.write(at,0)
    for off,value in enumerate(actor):p.write(a+off,value)
    place(p,136,112);p.write(0xc305,0);p.write(a+4,100)
    for _ in range(20):
        # Keep the unfrozen flight exactly on the player after its update;
        # merely changing its display anchor leaves the old orbit center.
        for off in range(33,44):p.write(a+off,0)
        for off,value in [(17,112),(19,136),(38,136),(40,112)]:p.write(a+off,value)
        p.write(0xc313,136);p.write(0xc311,112)
        p.frame(0);assert p.mem[a+19]==136 and p.mem[a+17]==112
    assert p.mem[0xc318]==18
    # Prepare a genuine active contact box before freezing; changing only
    # display coordinates on a cached actor leaves its old internal center.
    p=SmsProbe.load('western-junction');actor=bytes(p.mem[a:a+48])
    for at in range(0xc600,0xc900):p.write(at,0)
    for off,value in enumerate(actor):p.write(a+off,value)
    for off in range(33,44):p.write(a+off,0)
    for off,value in [(17,112),(19,136),(38,136),(40,112)]:p.write(a+off,value)
    place(p,136,112);p.write(0xc305,255);p.frame(0)
    assert p.mem[a+19]==136 and p.mem[a+17]==112
    p.write(a+6,255);p.write(0xc305,0);run(p,0,20)
    assert p.mem[0xc318]==24 and p.mem[a+19]==136 and p.mem[a+17]==112
    print('PASS SMS flying enemy: 2048 steering/orbit fields, velocity resets, boundary damping, growing radii, 6 contact damage, frozen immunity and source-19 firing every 128 fields')


if __name__=='__main__':check()
