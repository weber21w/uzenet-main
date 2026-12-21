"""Decode the initial physical layout of the three supported overworld rooms.

Mirrors LoadRoomObject, TreeMacroHandler and SmallHouseMacroHandler. This is
deliberately a bounded decoder: other macros/stateful objects fail explicitly.
GBC visual overlays are not used to infer collision.
"""
from pathlib import Path
import re

SRC = Path(__file__).resolve().parents[1] / 'disassembly/src'
WALKABLE = (0x00, 0x05, 0x06, 0x09)


def section(path, label):
    text = (SRC/path).read_text().split(label+'::',1)[1]
    return re.split(r'^\w+::',text,maxsplit=1,flags=re.M)[0]


def constants():
    values = {'ROOM_END':0xFE}
    for name in ('physics.asm','animated_tiles.asm'):
        for key, value in re.findall(r'DEF\s+(\w+)\s+EQU\s+\$([0-9A-Fa-f]+)',
                                     (SRC/'constants'/name).read_text()):
            values[key] = int(value,16)
    return values


def assembly_bytes(text):
    names = constants()
    result = []
    for line in text.splitlines():
        line = line.split(';')[0]
        if not re.search(r'\bdb\b',line): continue
        for expression in re.split(r'\bdb\b',line,maxsplit=1)[1].split(','):
            value = 0
            for term in expression.split('|'):
                term = term.strip()
                value |= int(term[1:],16) if term.startswith('$') else names[term]
            if not 0 <= value <= 255: raise ValueError(expression)
            result.append(value)
    return bytes(result)


def physics_table():
    data = assembly_bytes(section('data/objects/physics.asm','OverworldObjectPhysicFlags'))
    if len(data) != 256: raise ValueError('Incomplete overworld physics table')
    return data


def room_stream(room):
    if room not in (0xA2,0xA3,0xB2): raise ValueError('Room not yet supported')
    return assembly_bytes(section('data/rooms/overworld_b.asm',f'Overworld{room:02X}'))


def decode(room):
    stream = room_stream(room)
    area = bytearray([0xFF]*256)
    for y in range(8):
        for x in range(10): area[0x11+y*16+x] = stream[1]
    warps = []
    i = 2
    while i < len(stream):
        command = stream[i]; i += 1
        if command == 0xFE:
            if i != len(stream): raise ValueError('Trailing room commands')
            break
        if command & 0xF0 == 0xE0:
            warps.append(bytes([command])+stream[i:i+4]); i += 4
            continue
        count, step, position = 1, 1, command
        if command & 0xF0 in (0x80,0xC0):
            count, step = command & 15, 16 if command & 0x40 else 1
            if not count: raise ValueError('Zero length object strip')
            position = stream[i]; i += 1
        obj = stream[i]; i += 1
        start = (0x11+position)&255
        if obj == 0xF5:
            # CopyTreeObjectsToRoom leaves L at start+17. The strip adds
            # F1 horizontally or 0F vertically: net +2 or +32, not +1/+16.
            if start & 15 == 0: start = (start-16)&255
            for n in range(count):
                base = (start+n*step*2)&255
                for offset, low, overlap, bush in ((0,0x25,0x29,None),(1,0x26,0x2A,None),
                                                  (16,0x27,0x2A,0x82),(17,0x28,0x29,0x83)):
                    at = (base+offset)&255
                    old = area[at]
                    area[at] = bush if bush is not None and old >= 0x8A else low if old < 0x10 else overlap
        elif obj == 0xFD:
            if count != 1: raise ValueError('Repeated house macro unsupported')
            offsets = assembly_bytes(section('code/overworld_macros.asm','SmallHouseObjectOffsets'))
            ids = assembly_bytes(section('code/overworld_macros.asm','SmallHouseObjectIds'))
            if offsets[-1] != 255 or len(offsets) != len(ids)+1: raise ValueError('Invalid house macro')
            for offset, value in zip(offsets,ids): area[(start+offset)&255] = value
        elif obj in (0x04,0x0A,0x0B,0x0C,0x0D,0x44,0x45,0x5C,0x62,0xE1):
            for n in range(count): area[(start+n*step)&255] = obj
        else:
            raise ValueError(f'Unimplemented physical object {obj:02X}')
    else:
        raise ValueError('Missing room terminator')
    objects = bytes(area[0x11+y*16+x] for y in range(8) for x in range(10))
    table = physics_table()
    flags = bytes(table[obj] for obj in objects)
    return objects, flags, warps


def can_stand(flags, x, y):
    # Initial native movement uses a 10x8 foot box, not original subpixel physics.
    if not (0 <= x <= 144 and 16 <= y <= 128): return False
    return all(flags[((py-16)//16)*10+px//16] in WALKABLE
               for px in (x+3,x+12) for py in (y+8,y+15))


def spawn(flags):
    choices = [(x,y) for y in range(16,129) for x in range(145) if can_stand(flags,x,y)]
    if not choices: raise ValueError('Room has no safe spawn')
    return min(choices,key=lambda p:(abs(p[0]-72)+abs(p[1]-88),p[1],p[0]))
