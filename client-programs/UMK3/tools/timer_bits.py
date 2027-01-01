"""Losslessly pack the inherited 5x8 timer for direct resident-SPI row reads."""
import json,re


def pack(rows):
    assert len(rows)==80 and all(0<=v<32 for v in rows)
    bits=sum(v<<(i*5) for i,v in enumerate(rows))
    return bits.to_bytes(50,'little')


def export(out,allocate):
    p=out/'timer_font.h';text=p.read_text()
    rows=[int(n) for n in re.findall(r'\d+',text.split('=',1)[1])]
    data=pack(rows);address=allocate(data)
    p.write_text('#pragma once\n#define MK_TIMER_BITS %dUL\n'%address)
    (out/'timer-bits.json').write_text(json.dumps(dict(offset=address,bytes=50,cache_offset=None,storage='resident_spi',row_read_bytes=2,
        glyphs=[rows[n*8:n*8+8] for n in range(10)],source='Unchanged ../MortalKombat timer_font.h; 80 five-bit rows'),indent=2)+'\n')
