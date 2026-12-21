"""Independent SMS pixel/flags oracle and compiled native dungeon-bank checks."""
import os,subprocess
from build import ROOT,BUILD,tool
from extract_dungeons import capture,ROOMS,OUT
from rom_machine import SmsProbe
from extract_game import rgb332

def check():
    info=capture();reference=bytearray()
    for room in ROOMS:
        p=SmsProbe.load('lab1-room-'+str(room));base=(p.regs[2]&14)<<10
        for y in range(160):
            for x in range(256):
                at=base+2*((y//8)*32+x//8);entry=p.vram[at]|p.vram[at+1]<<8
                # Read bitplanes directly rather than using the production
                # extractor's tile conversion or packed-map indices.
                xx=7-(x&7) if entry&512 else x&7;yy=7-(y&7) if entry&1024 else y&7
                at=(entry&511)*32+yy*4;shift=7-xx
                color=sum(((p.vram[at+b]>>shift)&1)<<b for b in range(4))|((entry>>7)&16)
                reference.append(rgb332(p.cram[color]))
        reference.extend(p.mem[0xd601+i*2] for i in range(640));reference.extend(p.mem[0xdc00:0xdca0])
    (OUT/'oracle.bin').write_bytes(reference)
    exe=OUT/'test_bank.exe'
    subprocess.run([os.environ.get('CC','gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(ROOT),str(ROOT/'tests/test_dungeon_bank.c'),str(ROOT/'game/dungeon_bank.c'),'-o',str(exe)],check=True)
    subprocess.run([str(exe),str(OUT/'LAB1.DAT'),str(OUT/'oracle.bin')],check=True)
    subprocess.run([tool('avr-gcc'),'-mmcu=atmega644','-std=gnu99','-Os','-Wall','-Wextra','-Werror','-c',str(ROOT/'game/dungeon_bank.c'),'-o',str(OUT/'dungeon_bank.o')],check=True)
    print('PASS AVR compile; original entrance, outdoor return gates, all 16 room captures; native integration remains pending')
    return info
if __name__=='__main__':check()
