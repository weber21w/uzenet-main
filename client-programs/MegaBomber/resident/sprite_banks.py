"""Build exact per-arena packed sprite banks for the single-file MIDI package."""
from pathlib import Path
import subprocess

def build_bank(root, work, tc, map_id, log):
    probe=work/'sprite_bank.c'
    probe.write_text('#include <avr/pgmspace.h>\n#if MAP == 20\n#include "data/graphics/map20/defines.inc"\n#endif\n#include "data/graphics/sprites.inc"\n')
    (work/'dep').mkdir(exist_ok=True)
    subprocess.run(list(map(str,[tc/'avr-gcc','-mmcu=atmega644','-Os','-fdata-sections','-I',root,
        f'-DMAP={0 if map_id==29 else map_id}','-MD','-MF',work/'dep/sprite_bank.d','-c',probe,'-o',work/'sprite_bank.o'])),stdout=log,stderr=subprocess.STDOUT,check=True)
    subprocess.run(list(map(str,[tc/'avr-objcopy','-O','binary','-j','.progmem.data.GameSprites',work/'sprite_bank.o',work/'sprites.bin'])),stdout=log,stderr=subprocess.STDOUT,check=True)
    data=(work/'sprites.bin').read_bytes()
    assert data and len(data)%32==0 and len(data)<=15*512,(map_id,len(data))
    return data
