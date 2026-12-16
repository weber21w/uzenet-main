#!/usr/bin/env python3
"""Verify imported geometry and reject corrupt or malformed multi-course packs."""
from pathlib import Path
import contextlib,io,struct,tempfile
from verify_course_pack import verify_pack,crc16_ccitt
root=Path(__file__).resolve().parent.parent
pack=(root/'data/ArduGolfCourses.dat').read_bytes()
original=(root/'tools/upstream/levels_serene.bin').read_bytes()
assert pack[5]==2
serene=struct.unpack_from('<H',pack,14)[0]
assert pack[serene]==2 and pack[serene+19]==1
assert pack[serene+256:]==original[256:], 'Serene geometry differs from upstream'
with tempfile.TemporaryDirectory(prefix='ardugolf-catalog-') as temp:
    path=Path(temp)/'pack.dat'
    cases=[]
    for offset in [5,12,14,serene+19,serene+256+880]:
        b=bytearray(pack);b[offset]^=1;cases.append(b)
    for kind in ['overlap','duplicate','too_many','unterminated','bad_vertex']:
        b=bytearray(pack)
        if kind=='overlap':struct.pack_into('<H',b,14,32)
        elif kind=='duplicate':b[serene+19]=0
        elif kind=='too_many':b[5]=4
        elif kind=='unterminated':b[serene+20:serene+52]=b'X'*32
        elif kind=='bad_vertex':b[serene+256+324]=255
        b[10:12]=b'\0\0';struct.pack_into('<H',b,10,crc16_ccitt(b));cases.append(b)
    for b in cases:
        path.write_bytes(b)
        try:
            with contextlib.redirect_stdout(io.StringIO()):verify_pack(path)
        except ValueError:pass
        else:raise AssertionError('malformed catalog accepted')
print('PASS original Serene geometry preserved; corrupt CRC/directory, duplicate IDs, names and vertex bounds rejected')
