"""Original-metasprite combinations for lossless split-palette qualification.

The combinations exercise renderer inputs; they do not assert that the complete
original game reaches these object placements in an actual gameplay trace.
"""
import json
from metasprites import extract_metasprites


def add_records(rom,cpu,placements):
    files,_=extract_metasprites(rom)
    records=json.loads(files['metasprites/catalog.json'])['records']
    active=[cpu[0x200+i:0x204+i] for i in range(0,256,4) if cpu[0x200+i]<239]
    for index,x,y in placements:
        active.extend(bytes(((y+dy-1)&255,tile,attr,(x+dx)&255))
                      for dx,dy,attr,tile in records[index]['quads'])
    assert len(active)<=64,'probe exceeds original OAM capacity'
    state=bytearray(cpu)
    state[0x200:0x300]=b''.join(active)+bytes((240,0,0,0))*(64-len(active))
    return bytes(state)


NINE_COLOR_PLACEMENTS=((60,32,32),(83,112,72))
