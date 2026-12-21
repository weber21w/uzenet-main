"""Verify the original eastern river screen, return route and bridge collision."""
from rom_machine import SmsProbe
from extract_game import outer_routes


def place(p,x,y):
    for a,v in [(0xc313,x),(0xc311,y),(0xc312,0),(0xc310,0),(0xc304,0),
                (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)


def run(p,button,fields):
    for _ in range(fields):p.write(0xc305,255);p.frame(button)


def check():
    outer_routes()
    p=SmsProbe.load('river-grove')
    assert p.mem[0xc0b9]==134 and p.mem[0xc01d]==12 and p.mem[0xc065]==0x82
    assert list(p.mem[0xc600:0xc6f0:48])==[32,32,32,46,0]
    assert [p.mem[0xc618+i*48] for i in range(4)]==[6,6,6,12]
    assert bytes(p.mem[0x5871:0x5873])==bytes([87,8])
    sites=[i for i in range(16,144) if 1<=i%16<=14 and p.mem[0xdc00+i] in (87,8)]
    assert sites==[65,66,67,68,69,70,71,72,73,74,76,77,78]
    for a in range(0xc600,0xc900):p.write(a,0)
    # The source spends the first field selecting movement before velocity.
    place(p,184,104);run(p,1,46)
    assert (p.mem[0xc313],p.mem[0xc311])==(184,32)
    # Finish any source movement already queued at the turn, then cross back.
    run(p,2,60);assert p.mem[0xc313]==184 and p.mem[0xc311]>=104
    place(p,56,104);run(p,1,45);assert p.mem[0xc311]==88
    place(p,24,104);run(p,4,40);run(p,0,100)
    assert p.mem[0xc0b9]==133
    print('PASS SMS river grove: genuine east/return transitions, 3 axe enemies + river creature, bridge and water collision, 13 distinct surfacing sites')


if __name__=='__main__':check()
