"""Verify drop tables and pickup amounts by executing original ROM routines."""
import json
from build import BUILD
from rom_machine import SmsProbe

def call(p,address):
    p.cpu.sp=0xd000;p.mem[0xd000:0xd002]=b'\x00\x40'
    p.cpu.pc=address;p.cpu.set_breakpoint(0x4000)
    for _ in range(8):
        p.cpu.ticks_to_stop=60000;p.cpu.run()
        if p.cpu.pc==0x4000:return
    raise AssertionError(('Original routine did not return',hex(p.cpu.pc)))

def check():
    fixtures=[]
    for kind in (32,33,38,39,41,42,58,43,46,51,36,35,44):
        p=SmsProbe.load('field');p.rom=bytearray(p.rom);base=12*0x4000;n=p.rom[base+0x226d]
        ids=p.rom[base+0x226e:base+0x226e+n];group=p.rom[base+0x226e+n+ids.index(kind)] if kind in ids else p.mem[0xc0ba]
        table=p.rom[base+0x22ae+group*16:base+0x22be+group*16]
        observed=[]
        for random in range(256):
            for a in range(0xc4b0,0xc600):p.write(a,0)
            for a,v in [(0xc600,1),(0xc607,kind),(0xc60b,4),(0xc611,112),(0xc613,128),(0xc046,16)]:p.write(a,v)
            # Control only the random-byte source; all selection/allocation
            # instructions execute unmodified in the original death routine.
            p.rom[0x04e1:0x04e4]=bytes([0x3e,random,0xc9]);p.remap();p.cpu.ix=0xc600
            call(p,0x4b30);drop=p.mem[0xc4b0]
            at=(random>>5)*2;expected=table[at+1] if random&31<table[at] else 0
            assert drop==expected,(kind,random,drop,expected)
            observed.append(drop)
        fixtures.append({'kind':kind,'outcomes':observed})
    for kind,address in [(8,0x28e9),(9,0x2955),(10,0x2979),(11,0x29a5),(12,0x29e9)]:
        p=SmsProbe.load('field');p.cpu.ix=0xc4b0
        # Only replace the shared collision predicate with success. The
        # original reward arithmetic/clamps run unchanged.
        p.mem[0x2add:0x2adf]=b'\x37\xc9'
        for health,mana,coins in [(5,5,10),(23,23,254)]:
            p.write(0xc318,health);p.write(0xc0db,mana);p.write(0xc0dd,coins)
            call(p,address)
            assert p.mem[0xc0dd]==min(255,coins+(1 if kind==8 else 5 if kind==9 else 0))
            assert p.mem[0xc318]==min(24,health+(8 if kind==10 else 24 if kind==11 else 0))
            assert p.mem[0xc0db]==min(24,mana+(8 if kind==12 else 0))
    (BUILD/'loot-source.json').write_text(json.dumps(fixtures)+'\n')
    (BUILD/'loot_reference.bin').write_bytes(b''.join(bytes([v['kind'],*v['outcomes']]) for v in fixtures))
    print('PASS SMS source: all 3328 enemy drop outcomes, five pickup amounts and saturation')

if __name__=='__main__':check()
