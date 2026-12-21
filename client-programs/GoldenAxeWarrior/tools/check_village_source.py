"""Verify village doors and free inn healing against the original SMS game."""
from extract_game import bootstrap, interiors
from rom_machine import SmsProbe


def check():
    bootstrap()
    interiors()
    for name,room,x,y in [('village-upper',0,136,64),('village-lower',2,72,96)]:
        p=SmsProbe.load(name)
        assert p.mem[0xc0b9]==room and p.mem[0xc313]==136 and p.mem[0xc311]==152
        for f in range(100):p.frame(2 if f<10 else 0)
        assert (p.mem[0xc0b9],p.mem[0xc313],p.mem[0xc311])==(148,x,y)
    p=SmsProbe.load('village-upper')
    for address,value in [(0xc313,216),(0xc311,88),(0xc318,5),(0xc0db,0),(0xc304,0)]:
        p.write(address,value)
    for f in range(120):p.frame(1 if f<25 else 0)
    assert p.mem[0xc01d]==22 and p.mem[0xc318]==5
    for f in range(420):p.frame(32 if f<4 else 0)
    assert p.mem[0xc318]==24
    assert p.mem[0xc0db]==0 # This free inn restores life, not magic.
    print('PASS SMS source: two village doors/returns and inn restoration from 5 to 24 life')


if __name__=='__main__':check()
