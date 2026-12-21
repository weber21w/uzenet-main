"""Verify statue hazard timing, random thresholds and the genuine forest route."""
from extract_game import outer_routes
from rom_machine import SmsProbe
from check_loot_source import call
from check_river_grove_source import place, run


def check():
    outer_routes()
    p=SmsProbe.load('statue-forest')
    assert p.mem[0xc0b9]==81 and 102 not in p.mem[0xdc00:0xdca0]
    assert bytes(p.mem[0xdc00:0xdca0]).count(3)==45
    assert [p.mem[0xc600+i*48] for i in range(8)]==[45,45,0,43,43,43,43,0]
    place(p,40,152);run(p,2,40);run(p,0,100);assert p.mem[0xc0b9]==97
    place(p,40,24);run(p,1,40);run(p,0,100);assert p.mem[0xc0b9]==81
    for choice in range(16):
        for delay in range(16):
            p=SmsProbe.load('statue-forest');p.rom=bytearray(p.rom)
            # Replace only the two refresh-register random reads. Allocation,
            # the chance branch and timer arithmetic execute original code.
            for address,value in ((0x89f8,choice),(0x8a05,delay)):
                at=2*0x4000+address-0x8000
                assert p.rom[at:at+2]==bytes([0xed,0x5f])
                p.rom[at:at+2]=bytes([0x3e,value])
            p.write(0xffff,2);p.cpu.ix=0xc600;p.write(0xc604,0)
            for address in range(0xc780,0xc900):p.write(address,0)
            call(p,0x89f3)
            assert p.mem[0xc604]==113+delay
            assert p.mem[0xc780]==(20 if choice>=8 else 0)
            if choice>=8:assert (p.mem[0xc793],p.mem[0xc791])==(104,80)
    p=SmsProbe.load('statue-forest');p.write(0xc604,32);p.write(0xc606,20)
    run(p,0,10);assert p.mem[0xc604]==32 and p.mem[0xc606]==10
    p=SmsProbe.load('statue-forest');p.cpu.ix=0xc4b0
    p.mem[0x2add:0x2adf]=bytes([0x37,0xc9]);call(p,0x2a11)
    assert p.mem[0xc606]==255 and p.mem[0xc636]==255
    print('PASS SMS statue forest: genuine return/entry, two permanent emitters, four floor changers, 256 chance/delay cases, source-20 shots and clock freeze')


if __name__=='__main__':check()
