"""Verify the original river bend, ocean shore and retained encounter facts."""
from extract_game import outer_routes
from rom_machine import SmsProbe
from check_river_grove_source import place, run


def check():
    outer_routes()
    p=SmsProbe.load('river-bend')
    assert p.mem[0xc0b9]==161 and list(p.mem[0xc600:0xc6f0:48])==[39,39,32,32,32]
    assert [p.mem[0xc618+i*48] for i in range(5)]==[6]*5
    place(p,24,24);run(p,4,40);run(p,0,100);assert p.mem[0xc0b9]==160
    place(p,240,24);run(p,8,40);run(p,0,100);assert p.mem[0xc0b9]==161
    place(p,184,24);run(p,1,40);run(p,0,100);assert p.mem[0xc0b9]==145
    place(p,184,152);run(p,2,40);run(p,0,100);assert p.mem[0xc0b9]==161
    p=SmsProbe.load('ocean-shore')
    assert p.mem[0xc0b9]==176 and list(p.mem[0xc600:0xc6f0:48])==[51,39,39,0,0]
    assert [p.mem[0xc618+i*48] for i in range(3)]==[6]*3
    place(p,32,24);run(p,1,40);run(p,0,100);assert p.mem[0xc0b9]==160
    place(p,32,152);run(p,2,40);run(p,0,100);assert p.mem[0xc0b9]==176
    # Kill a real original monster with the original weapon path. The offline
    # fixture lowers only its remaining HP and freezes movement for alignment.
    p=SmsProbe.load('southern-glade')
    for i in range(4):p.write(0xc606+i*48,255)
    p.write(0xc618,2);p.write(0xc613,120);p.write(0xc611,80)
    place(p,120,96);p.write(0xc30a,0);p.write(0xc305,255)
    p.frame(32);run(p,0,80);assert not p.mem[0xc600]
    place(p,112,24);run(p,1,40);run(p,0,100);assert p.mem[0xc0b9]==144
    place(p,112,152);run(p,2,40);run(p,0,100)
    assert p.mem[0xc0b9]==160 and not p.mem[0xc600]
    assert list(p.mem[0xc630:0xc6c0:48])==[39,39,39]
    print('PASS SMS southern routes: six real transitions, original encounters, ocean jumper and killed-monster retention across a return visit')


if __name__=='__main__':check()
