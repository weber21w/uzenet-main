"""Death/respawn inputs only; expected effects execute the original code."""
import json
from room_assets import extract_room_data
from transition_vectors import cases as transition_cases


def cases(rom):
    base=transition_cases(rom)[0];rows=[]
    levels=json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])['levels']
    def add(name,kind,actor=0,patch=None):
        b=bytearray(base[4]);b[0x787:0x791]=bytes(10)
        b[0x431:0x433]=bytes([3,2]);b[0x451:0x453]=bytes([2,1])
        if patch:
            for p,v in patch.items():b[p]=v
        rows.append((name,kind,actor,0,bytes(b),base[5],base[6]))
    for kind in range(12):add(f'entry-{kind}',kind)
    for clock_kind,clock,flags in ((0,0x406,0x3d),(1,0x400,0x1d)):
        for value in range(256):
            add(f'clock-flags-{clock_kind}-{value}',clock_kind,patch={flags:value})
            for digit in (0,1,3,4):
                patch={clock+i:ord('0') for i in (0,1,3,4)};patch[clock+digit]=value
                add(f'clock-digit-{clock_kind}-{digit}-{value}',clock_kind,patch=patch)
    for actor in (0,32):
        clock=0x400+(6 if actor else 0);deadline=0x787+(5 if actor else 0)
        for value in range(256):
            add(f'death-flags-{actor}-{value}',3,actor,patch={actor+0x26:value,actor+0x39:0x40})
            add(f'death-expired-{actor}-{value}',3,actor,patch={actor+0x1d:value,actor+0x26:0x80,actor+0x39:0x40})
            add(f'phase-flags-{actor}-{value}',4,actor,patch={actor+0x39:value,actor+0x1d:0x86})
            add(f'same-x-{actor}-{value}',10,actor,patch={0x22:value,0x42:value^255})
            add(f'same-y-{actor}-{value}',10,actor,patch={0x22:3,0x42:3,0x23:value,0x43:value})
            for digit in (0,1,3,4):
                patch={clock+i:ord('0') for i in (0,1,3,4)};patch[clock+digit]=value
                add(f'deadline-digit-{actor}-{digit}-{value}',7,actor,patch=patch)
        for mismatch in (-1,0,1,2,3,4):
            for kind in (5,8):
                patch={deadline+i:base[4][clock+i] for i in range(5)}
                if mismatch>=0:patch[deadline+mismatch]^=1
                add(f'clock-match-{kind}-{actor}-{mismatch}',kind,actor,patch=patch)
        for timer in (b'00:00',b'00:01',b'00:09',b'00:10',b'00:29',b'00:30',b'00:31',b'01:00',b'03:00',b'99:59'):
            for held in (0,1,2,5,6,9,12,13):
                for view in (0,1,2):
                    patch={clock+i:v for i,v in enumerate(timer)}
                    patch.update({actor+0x26:0x80,actor+0x2a:held,0x8b:view,0xbe:view})
                    for kind in (3,6):add(f'penalty-{kind}-{actor}-{timer.decode()}-{held}-{view}',kind,actor,patch=patch)
        for busy in (0,1,25,255):
            add(f'both-death-{actor}-{busy}',2,actor,patch={0x26:0x80,0x46:0x80,0x37:busy,0x57:busy})
    for view in (0,1,2,32,255):
        for owner in range(256):add(f'split-{view}-{owner}',11,patch={0x8b:view,0xbe:255,0xbb:owner})
    for level,row in enumerate(levels):
        active=[c for c in row['active_cells'] if c['floor']==0]
        first,last=active[0],active[-1]
        for actor in (0,32):
            for shared_room in (False,True):
                other=actor^32;target=first if actor==0 else last
                patch={0x5d:level,0xbc:row['source']&255,0xbd:row['source']>>8,
                       0x431:first['x'],0x432:first['y'],0x451:last['x'],0x452:last['y'],
                       0x22:first['x'],0x23:first['y'],0x24:0,0x42:last['x'],0x43:last['y'],0x44:0}
                if shared_room:patch[other+0x22]=target['x'];patch[other+0x23]=target['y']
                for flags in (0,1,2,4,0x40,0x80,0xff):
                    add(f'respawn-{actor}-{level}-{int(shared_room)}-{flags}',9,actor,
                        patch={**patch,actor+0x1d:flags,actor+0x26:0x80,actor+0x39:0xff})
    return rows
