"""Verify the northern rocky pass and its non-shooting type-35 flyer."""
import struct
from build import BUILD
from rom_machine import SmsProbe
from extract_game import outer_routes
from check_loot_source import call
from check_river_grove_source import place,run

def check():
    outer_routes()
    for name,x,y,button,target in [('east-river',80,24,1,117),('rocky-pass',80,152,2,133)]:
        p=SmsProbe.load(name);place(p,x,y);run(p,button,40);run(p,0,100)
        assert p.mem[0xc0b9]==target and not p.mem[0xc040],(name,p.mem[0xc0b9])
    p=SmsProbe.load('rocky-pass');assert p.mem[0xc065]==0x82
    assert list(p.mem[0xc600:0xc780:48])==[33,33,33,35,0,0,0,0]
    assert list(p.mem[0xc618:0xc798:48])==[10,10,10,2,0,0,0,0]
    before=bytes(p.mem[0xd600:0xdca0]);run(p,0,100);assert before==bytes(p.mem[0xd600:0xdca0])
    p.write(0xffff,2);a=0xc690
    sine=[v-256 if v&128 else v for v in p.mem[0x8000:0x8100]]
    assert list(p.mem[0x8750:0x8754])==[4,0,6,0]
    for off in range(32,48):p.write(a+off,0)
    for at,value in [(a+19,128),(a+17,80),(a+11,3),(a+4,0),(0xc046,19)]:p.write(at,value)
    p.cpu.ix=a;call(p,0x8601)
    for at in range(0xc780,0xc900):p.write(at,0)
    cx=128*256;cy=80*256;vx=vy=radius=0;phase=98;x=128;y=80
    reference=bytearray(b'GAWFLY1\0')
    for frame in range(2048):
        tx=(40,216,136,24)[(frame//97)&3];ty=(40,136,80,24)[(frame//173)&3]
        p.write(0xc313,tx);p.write(0xc311,ty);p.cpu.ix=a;call(p,0x8642)
        vx=(-4 if tx<x else 4)+(vx if abs(vx>>8)<2 else 0)
        if not 32<=cx>>8<224:vx>>=1
        cx=(cx+vx)&65535
        vy=(-4 if ty<y else 4)+(vy if abs(vy>>8)<2 else 0)
        if not 32<=cy>>8<120:vy>>=1
        cy=(cy+vy)&65535;radius=min(radius+1,16)
        x=((cx>>8)+((sine[(phase+64)&255]*radius)>>7))&255
        y=((cy>>8)+((sine[phase]*min(radius,12))>>7))&255
        phase=(phase+5)&255;direction=(1,2,0,3)[((phase-32)&192)>>6]
        actual=struct.unpack('<HH',bytes(p.mem[a+37:a+41]))
        velocity=struct.unpack('<hh',bytes(p.mem[a+33:a+37]))
        assert (*actual,*velocity,p.mem[a+41],p.mem[a+42],p.mem[a+19],p.mem[a+17],p.mem[a+10],p.mem[a+4])==(cx,cy,vx,vy,phase,radius,x,y,direction,0)
        assert not any(p.mem[0xc780:0xc900:48]),'Type 35 must never shoot'
        reference.extend(bytes((tx,ty))+struct.pack('<HHhhBBBBBB',cx,cy,vx,vy,phase,radius,x,y,direction,0))
    (BUILD/'moth_reference.bin').write_bytes(reference)
    # A true active body contact: preserve its orbit center as well as anchor.
    p=SmsProbe.load('rocky-pass');run(p,0,100);actor=bytes(p.mem[a:a+48])
    for at in range(0xc600,0xc900):p.write(at,0)
    for off,value in enumerate(actor):p.write(a+off,value)
    for _ in range(20):
        for off in range(33,44):p.write(a+off,0)
        for off,value in [(17,112),(19,136),(38,136),(40,112)]:p.write(a+off,value)
        place(p,136,112);p.write(0xc305,0);p.frame(0)
        if p.mem[0xc318]!=24:break
    assert p.mem[0xc318]==22
    print('PASS SMS rocky pass: two real transitions, four original monsters, 2048 type-35 steering fields, no firing and two contact damage')

if __name__=='__main__':check()
