"""Original interaction/spawn/transition input states, never expected outputs."""
import json
import random
from room_assets import extract_room_data


def cases(rom):
    rng = random.Random(0x96b3)
    metadata = json.loads(extract_room_data(rom)[0]["rooms/metadata.json"])
    records = {row["source"]:row["cells"] for row in metadata["interaction_probes"]}
    pointers = [int.from_bytes(rom.prg[0x1791+i*2:0x1793+i*2],"little") for i in range(15)]
    result = []
    def add(name, kind, actor=0, patch=None):
        before = bytearray(rng.randbytes(2048))
        before[0],before[1],before[7],before[0x81],before[0x57a] = 0x88,0x1e,0,0,0
        before[0x5d],before[0x0d],before[0x1c],before[0x8e] = 0,0,0,0
        before[0x8c],before[0x8d] = 9,7
        before[0xbc:0xbe] = rom.prg[0x4105:0x4107]
        for offset in (0,32):
            for address,value in ((0x1d,0x80),(0x1e,0x68),(0x1f,0x5a),(0x20,0x68),(0x21,0x5a),
                                  (0x22,3 if offset==0 else 2),(0x23,2 if offset==0 else 1),
                                  (0x24,0),(0x25,4),(0x2a,0),(0x37,0)):
                before[address+offset] = value
        if patch:
            for address,value in patch.items(): before[address] = value
        palette = bytearray(b&63 for b in rng.randbytes(32))
        for i in (0,4,8,12): palette[i+16] = palette[i]
        video = rng.randbytes(2048)+palette+bytes([0x1e,0,0,0])
        pads = bytes([len(result)*37&255,len(result)*73&255,len(result)*19&255])
        result.append((name,kind,actor,bytes(before),video,pads))
    for kind in range(14): add(f"entry-{kind}",kind)
    for record,pointer in enumerate(pointers):
        cells = {tuple(p) for p in records[pointer]}
        for actor in (0,32):
            for x,y in sorted(cells):
                for snap_gate in (0,1):
                    add(f"probe-hit-{record}-{actor}-{x}-{y}-{snap_gate}",1,actor,
                        {0x8e:record,0x8c:x,0x8d:y,0x37+actor:snap_gate,
                         0x32+actor:0xa5,0x33+actor:0x5a})
            for x,y in ((0,0),(31,31),(255,255),(0,31),(31,0),*(tuple(rng.randrange(32) for _ in range(2)) for _ in range(11))):
                add(f"probe-grid-{record}-{actor}-{x}-{y}",1,actor,{0x8e:record,0x8c:x,0x8d:y})
    for value in range(256):
        for actor in (0,32):
            add(f"project-{value}-{actor}",0,actor,
                {0x1e+actor:value,0x1f+actor:(value*73+13)&255,0x25+actor:value})
            add(f"facing-{value}-{actor}",4,actor,{0x0d:value,0x25+actor:value*37&255})
            add(f"respawn-{value}-{actor}",11,actor,{0x1c:value})
            add(f"stair-{value}-{actor}",12,actor,{0x9d:value,0x9e:value})
        actor = (value&1)*32
        add(f"cross-{value}-{actor}",10,actor,
            {0x25+actor:(1,2,4,8)[value>>1&3],0x1d+actor:value,0x22+actor:value,0x23+actor:value*37&255})
    for x in (0,7,8,248,255):
        for y in (0,7,8,248,255):
            for mask in (0,1,2,4,8):
                for actor in (0,32):
                    add(f"project-wrap-{x}-{y}-{mask}-{actor}",0,actor,
                        {0x1e+actor:x,0x1f+actor:y,0x25+actor:mask})
    for level in (*range(8),*range(128,136)):
        add(f"init-{level}",8,patch={0x5d:level})
        for actor in (0,32): add(f"spawn-{level}-{actor}",7,actor,{0x5d:level})
    for i in range(16):
        add(f"clear-{i}",6)
        for actor in (0,32): add(f"args-{i}-{actor}",5,actor)
    deltas = {1:(1,0),2:(-1,0),4:(0,1),8:(0,-1)}
    for selector in (0,32,255):
        for mask,(dx,dy) in deltas.items():
            for cell in range(35):
                y,x = divmod(cell,7)
                origin = 0 if selector==0 else 32
                destination = origin^32
                for adjacent in (True,False):
                    patch = {0x0d:selector,0x24:1,0x44:1,0x25+origin:mask|0xf0,
                             0x22+origin:x,0x23+origin:y,0x22+destination:(x+dx+(0 if adjacent else 2))&255,
                             0x23+destination:(y+dy)&255}
                    add(f"adjacent-{selector}-{mask}-{cell}-{int(adjacent)}",9,patch=patch)
    for floor in range(1,256):
        add(f"different-floor-{floor}",9,patch={0x24:0,0x44:floor})
    offsets = {1:(9,0),2:(-8,0),4:(0,4),8:(0,-2)}
    for level,row in enumerate(metadata["levels"]):
        pointer = row["source"]
        for index in range(70):
            floor,cell = divmod(index,35)
            y,x = divmod(cell,7)
            actor = (index&1)*32
            record = (index+level)%15
            cx,cy = records[pointers[record]][0]
            mask = (1,2,4,8)[index&3]
            dx,dy = offsets[mask]
            patch = {0x5d:level,0xbc:pointer&255,0xbd:pointer>>8,0x22+actor:x,0x23+actor:y,
                     0x24+actor:floor,0x25+actor:mask,0x1e+actor:(cx*8-dx+(index&7))&255,
                     0x1f+actor:(cy*8-dy+(index>>3&7))&255,0x37+actor:index&1}
            add(f"detect-{level}-{index}",2,actor,patch)
            add(f"both-detect-{level}-{index}",3,actor,patch)
        for index,cell in enumerate(row["active_cells"]):
            mask = (1,2,4,8)[index&3]
            dx,dy = deltas[mask]
            actor = (index&1)*32
            patch = {0x5d:level,0xbc:pointer&255,0xbd:pointer>>8,0x25+actor:mask,
                     0x22+actor:(cell['x']-dx)&255,0x23+actor:(cell['y']-dy)&255,
                     0x24+actor:cell['floor'],0x9d:13+index%3,0x9e:13+index%3}
            add(f"enter-{level}-{index}-{actor}",13,actor,patch)
    return result
