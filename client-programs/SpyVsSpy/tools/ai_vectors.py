"""Inputs only; all expectations execute original ROM instructions."""
from transition_vectors import cases as transition_cases
from room_assets import extract_room_data
from ai_assets import extract_ai_data
import json


def cases(rom):
    base=transition_cases(rom)[0];rows=[]
    def add(name,kind,actor=0,argument=0,patch=None):
        b=bytearray(base[4]);b[0x7b]=0;b[0xe5]=0;b[0xe9]=0;b[0x84]=0
        b[0x10]=1;b[0x90]=0;b[0x5e:0x60]=bytes([0x4c,0xf5])
        b[0x513:0x559]=bytes(70)
        for a in (0,32):
            for p,v in ((0x1d,0x81),(0x26,0),(0x37,0),(0x413,1),(0x414,90),(0x415,74),
                (0x416,0),(0x417,0),(0x41a,0),(0x41b,1),(0x41c,0),(0x41d,0),(0x41e,0),
                (0x420,0),(0x421,0),(0x423,0),(0x424,0),(0x425,1),(0x42a,0)):b[a+p]=v
        if patch:
            for p,v in patch.items():b[p]=v
        rows.append((name,kind,actor,argument,bytes(b),base[5],base[6]))
    for kind in range(47):add(f'entry-{kind}',kind)
    meta=json.loads(extract_ai_data(rom)[0]['ai/metadata.json'])
    levels=json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])['levels']
    for actor in (0,32):
        for value in range(256):
            add(f'actor-flags-{actor}-{value}',1,actor,patch={actor+0x1d:value})
            add(f'actor-request-{actor}-{value}',1,actor,patch={actor+0x41a:value})
            add(f'actor-busy-{actor}-{value}',1,actor,patch={actor+0x37:value})
            add(f'choose-count-{actor}-{value}',20,actor,patch={actor+0x423:value})
            add(f'patrol-phase-{actor}-{value}',20,actor,patch={actor+0x416:value})
            add(f'next-object-{actor}-{value}',18,actor,patch={actor+0x425:value})
            add(f'item-held-{actor}-{value}',22,actor,patch={actor+0x2a:value})
            add(f'patience-count-{actor}-{value}',36,actor,patch={actor+0x423:value})
            add(f'attack-wait-{actor}-{value}',46,actor,patch={actor+0x41d:value,0x84:value^255})
            add(f'visit-index-{actor}-{value}',14,actor,patch={actor+0x22:value,actor+0x23:0})
            add(f'object-bit-{actor}-{value}',10,actor,patch={0x10:value})
            add(f'reverse-{actor}-{value}',8,actor,patch={actor+0x417:value})
            add(f'select-object-{actor}-{value}',17,actor,patch={actor+0x425:value})
            for axis in (0,1):
                add(f'axis-{actor}-{axis}-{value}',25,actor,patch={actor+0x424:axis,
                    actor+0x1e:value,actor+0x1f:value*73&255})
            add(f'arrival-item-{actor}-{value}',26,actor,patch={actor+0x32:value})
            add(f'arrival-flags-{actor}-{value}',26,actor,patch={actor+0x33:value})
            add(f'shared-flags-{actor}-{value}',43,actor,patch={actor+0x420:value})
            add(f'avoid-health-{actor}-{value}',39,actor,patch={actor+0x38:value})
        for phase in range(256):
            add(f'phase-{actor}-{phase}',5,actor,patch={0xe9:phase,0x84:phase*73&255})
        for direction in (0,1,2,4,8,3,15):
            for other in (0,1,2,4,8,3,15):
                add(f'avoid-facing-{actor}-{direction}-{other}',39,actor,
                    patch={actor+0x25:direction,(actor^32)+0x25:other})
        for table,kind in (('separate',2),('shared',3)):
            for index,target in enumerate(meta['dispatch'][table]['targets']):
                add(f'dispatch-{actor}-{table}-{index}',kind,actor,
                    patch={0x5e:target&255,0x5f:target>>8})
                for entered in (0,1,255):
                    add(f'actor-state-{actor}-{table}-{index}-{entered}',1,actor,
                        patch={0x8b:table=='shared',actor+0x41b:index if table=='separate' else 1,
                            actor+0x41c:index,actor+0x421:entered})
        for x in (0,1,90,127,128,129,255):
            for y in (0,1,74,127,128,129,255):
                for axis in (0,1):
                    for object_id in (1,16):
                        add(f'shared-edge-{actor}-{x}-{y}-{axis}-{object_id}',43,actor,
                            patch={actor+0x1e:x,actor+0x1f:y,actor+0x424:axis,actor+0x413:object_id})
        for level,row in enumerate(levels):
            for cell in row['active_cells']:
                patch={0x5d:level,0xbc:row['source']&255,0xbd:row['source']>>8,
                    actor+0x22:cell['x'],actor+0x23:cell['y'],actor+0x24:cell['floor']}
                for kind in (4,9,19,23,34):
                    add(f'room-{actor}-{level}-{cell["index"]}-{kind}',kind,actor,patch=patch)
    for y in range(256):
        for direction in (0,1,2,4,8,3,255):add(f'raw-direction-{y}-{direction}',40,y,direction)
    return rows
