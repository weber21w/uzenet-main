"""Execute the source sea-jumper's trajectory and aimed-shot initializer."""
import struct
from build import BUILD
from rom_machine import SmsProbe
from check_loot_source import call
from extract_game import outer_routes


def check():
    outer_routes();p=SmsProbe.load('sea-coast');a=0xc690
    assert p.mem[0xc0b9]==135 and list(p.mem[0xc600:0xc6f0:48])==[38,46,46,51,38]
    assert p.mem[a+24]==6 and p.mem[a+25]==12
    assert p.mem[0x5872]==8
    reference=bytearray(b'GAWJMP1\0')
    for variant in range(4):
        p=SmsProbe.load('sea-coast');p.write(0xffff,2);p.cpu.ix=a
        for offset,value in [(44,variant),(34,0),(35,152),(38,0),(39,96),(42,0),(43,0),(46,192),(47,255)]:p.write(a+offset,value)
        call(p,0x8ead)
        for n in range(1,33):
            if n>1:call(p,0x420d)
            x=p.mem[a+19];y=p.mem[a+17]
            expected_x=152+(2 if variant&2 else -2)*n
            expected_y=96+(n*(n-(28 if variant&1 else 36)))//8
            assert (x,y)==(expected_x,expected_y),(variant,n,x,y)
            reference.extend(struct.pack('<hh',x,y))
    # The common 19 descriptor gives 8 damage, a four-pixel launch offset,
    # no animation, 96 fields and the slower 122/295 aimed vectors.
    for direction in range(8):
        p=SmsProbe.load('sea-coast');p.cpu.ix=0xc780;p.cpu.hl=0x3f57
        for b in range(0xc780,0xc7b0):p.write(b,0)
        dx=(64 if direction&1 else 16)*(-1 if direction&4 else 1)
        dy=(16 if direction&1 else 64)*(1 if direction&2 else -1)
        for b,v in [(0xc791,116),(0xc793,128),(0xc313,128+dx),(0xc311,112+dy)]:p.write(b,v)
        call(p,0x3ed6)
        vx=int.from_bytes(p.mem[0xc796:0xc798],'little',signed=True)
        vy=int.from_bytes(p.mem[0xc794:0xc796],'little',signed=True)
        assert (vx,vy)==((295 if direction&1 else 122)*(-1 if direction&4 else 1),(122 if direction&1 else 295)*(1 if direction&2 else -1))
        assert (p.mem[0xc799],p.mem[0xc791],p.mem[0xc784])==(8,112,96)
        assert p.mem[0xc78c]==p.mem[0xc78d]==0
    (BUILD/'leap_reference.bin').write_bytes(reference)
    # Run the full source animation machine, including carried counters.
    # Start fractional bases at rest instead of the cache's mid-flight values.
    p=SmsProbe.load('sea-coast');a=0xc690
    for b in list(range(0xc600,a))+list(range(a+48,0xc900)):p.write(b,0)
    for offset,value in [(1,12),(3,p.mem[a+3]|1),(8,0x9d),(9,0x88),(11,0),(12,3),(13,13),
                         (14,0),(19,152),(17,96),(16,0),(18,0),(34,0),(38,0),(44,2),
                         (6,0),(4,0),(42,0),(43,0),(46,192),(47,255)]:p.write(a+offset,value)
    phases=bytearray()
    for n in range(91):
        phase={12:6,14:4,16:4,18:7,10:5}[p.mem[a+1]]
        phases.extend(bytes((phase,p.mem[a+14],p.mem[a+19],p.mem[a+17])))
        p.write(0xc305,255);p.frame(0)
    assert phases[27*4]==4 and phases[60*4]==7 and phases[90*4]==5
    (BUILD/'leap_phases.bin').write_bytes(phases)
    print('PASS SMS sea coast: original encounter, four 32-field jump arcs, 64-pixel travel, 32-pixel lift, source-19 shot vectors/damage/lifetime')


if __name__=='__main__':check()
