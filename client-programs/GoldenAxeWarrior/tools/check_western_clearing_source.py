"""Check the original western clearing and both genuine room transitions."""
from extract_game import outer_routes
from rom_machine import SmsProbe
from check_river_grove_source import place, run


def check():
    outer_routes()
    p=SmsProbe.load('western-clearing')
    assert p.mem[0xc0b9]==144 and p.mem[0xc01d]==12
    assert list(p.mem[0xc600:0xc750:48])==[33,33,33,33,39,39,39]
    assert [p.mem[0xc618+i*48] for i in range(7)]==[10,10,10,10,6,6,6]
    # The western part of the southern border is blocked by trees.
    for a in range(0xc600,0xc900):p.write(a,0)
    place(p,56,136);run(p,2,80)
    assert p.mem[0xc0b9]==144 and p.mem[0xc311]<160
    place(p,240,24);run(p,8,40);run(p,0,100)
    assert p.mem[0xc0b9]==145
    place(p,24,24);run(p,4,40);run(p,0,100)
    assert p.mem[0xc0b9]==144
    place(p,112,152);run(p,2,40);run(p,0,100)
    assert p.mem[0xc0b9]==160 and list(p.mem[0xc600:0xc6f0:48])==[39,39,39,39,0]
    assert [p.mem[0xc618+i*48] for i in range(4)]==[6]*4
    for a in range(0xc600,0xc900):p.write(a,0)
    place(p,112,24);run(p,1,40);run(p,0,100)
    assert p.mem[0xc0b9]==144
    print('PASS SMS western clearing/glade: genuine west/south/return travel, four strong axe enemies, splitting slimes and tree collision')


if __name__=='__main__':check()
