"""Verify source prices, carrying limits, and feather/oil behavior offline."""
from extract_game import bootstrap, interiors
from rom_machine import SmsProbe


def shop(item,coins=200,keys=0,feather=0):
    p=SmsProbe.load('village-upper')
    for address,value in [(0xc313,40),(0xc311,88),(0xc304,0),
                          (0xc0dd,coins),(0xc0de,keys),(0xc0e9,feather)]:
        p.write(address,value)
    for f in range(120):p.frame(1 if f<25 else 0)
    assert p.mem[0xc01d]==22
    for _ in range(item):
        for f in range(10):p.frame(2 if f<2 else 0)
    # Horn subtraction is animated; wait for the complete transaction.
    for f in range(500):p.frame(32 if f<3 else 0)
    return p


def check():
    bootstrap();interiors()
    for item,cost,address in [(0,60,0xc0de),(1,60,0xc0e9),(2,130,0xc0e2)]:
        p=shop(item)
        assert p.mem[0xc0dd]==200-cost and p.mem[address]==1
    p=shop(0,coins=59);assert p.mem[0xc0dd]==59 and p.mem[0xc0de]==0
    p=shop(0,keys=255);assert p.mem[0xc0dd]==200 and p.mem[0xc0de]==255
    p=shop(1,feather=1);assert p.mem[0xc0dd]==200 and p.mem[0xc0e9]==1
    p=SmsProbe.load('west-field')
    p.write(0xc0df,9);p.write(0xc0e9,1)
    for f in range(180):p.frame(32 if f<3 else 0)
    assert p.mem[0xc0b9]==149 and p.mem[0xc0e9]==0
    p=SmsProbe.load('west-field')
    assert p.mem[0xc0bf]==0
    p.write(0xc0df,2);p.write(0xc0e2,1)
    for f in range(100):p.frame(32 if f<3 else 0)
    assert p.mem[0xc0e2]==1  # Oil is not consumed in a lit room.
    p=SmsProbe.load('village-upper');assert p.mem[0xc040]!=0
    p.write(0xc0df,9);p.write(0xc0e9,1)
    for f in range(100):p.frame(32 if f<3 else 0)
    assert p.mem[0xc0b9]==0 and p.mem[0xc0e9]==1
    print('PASS SMS source: three prices, insufficient funds, stock limits, feather return, outdoor oil retention')


if __name__=='__main__':check()
