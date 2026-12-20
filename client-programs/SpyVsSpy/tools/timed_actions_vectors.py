"""Use original action, player and service corpora on one compact native image."""
import json
from hashlib import sha256
from player_action_vectors import cases as action_cases
from timed_players_vectors import cases as player_cases
from timed_services_vectors import cases as service_cases
from room_assets import extract_room_data
from world_assets import extract_world_data


def cases(rom,suite):
    if suite=='services':
        rows=list(service_cases(rom));vector=next(r for r in rows if r['name']=='clear-high-palette-bytes')
        state=bytearray(vector['before']);state[0x55a]=state[0x56a]=0x8f
        return rows+[{**vector,'name':'palette-edge-8f','before':bytes(state)}]
    if suite=='players':
        return [dict(name=name,entry=pc,a=i*29&255,x=actor,y=actor//32 if pc==0xe075 else i*17&255,
            carry=i&1,before=before,pads=bytes(4),events=[]) for i,(name,pc,actor,before) in enumerate(player_cases())]
    from check_player_actions import FUNCTIONS
    rows=[]
    for name,kind,actor,arg,before,video,pads in action_cases(rom):
        state=bytearray(before);state[0xd3]=0;state[0xe2]=1
        rows.append(dict(name=name,entry=FUNCTIONS[kind][0],a=arg if len(FUNCTIONS[kind])>3 else 0xa5,
            x=actor,y=arg,carry=0,before=bytes(state),pads=bytes([pads[0],pads[1],0,pads[2]]),events=[]))
    # Exercise every original nonlocal return in the item-drop search. Every
    # other slot is occupied; start after the sole vacancy to force room wrap.
    planes=json.loads(extract_world_data(rom)[0]['world/metadata.json'])['item_plane_bases']
    rooms=json.loads(extract_room_data(rom)[0]['rooms/metadata.json'])['levels']
    for slot in range(6):
        level,cell=next((level,cell) for level,row in enumerate(rooms) for cell in row['active_cells'] if cell['layout_flags']&1<<slot)
        state=bytearray(rows[0]['before']);state[0x0d]=0xf5;state[0x0e]=(cell['index']+1)%70
        state[0xbc]=rooms[level]['source']&255;state[0xbd]=rooms[level]['source']>>8
        for plane in planes:state[plane:plane+72]=bytes([0xa3])*72
        state[planes[slot]+cell['index']]=0xb0
        spec=dict(name=f'nonlocal-drop-slot-{slot}',entry=0x85ea,a=0xa5,x=slot&1,y=0x5a,
            carry=slot&1,before=bytes(state),pads=bytes(4),events=[])
        rows.append(spec)
        # Locate both literal source PLA boundaries without interrupts, then
        # seed the PPU so real CPU/PPU recognition interrupts exactly there.
        # Only initial phase changes; no eligible deadline is supplied.
        from py65.devices.mpu6502 import MPU
        memory=list(bytes(state)+bytes(0x8000-2048)+rom.prg);cpu=MPU(memory=memory,pc=0x85ea)
        cpu.a=spec['a'];cpu.x=spec['x'];cpu.y=spec['y'];cpu.p=0x20|spec['carry'];cpu.sp=0xfd
        memory[0x1fe:0x200]=[255,0x6f]
        first_pla={4:0x8641,1:0x865f,3:0x867d,2:0x869b,0:0x86b9,5:0x86d7}[slot]
        found=set()
        for _ in range(100000):
            pc=cpu.pc;cpu.step()
            if pc in (first_pla,first_pla+1):
                absolute=241*341+1-3*(cpu.processorCycles-1);assert 0<=absolute<241*341
                scan,dot=divmod(absolute,341)
                rows.append({**spec,'name':spec['name']+f'-nmi-after-{pc:04x}',
                    'phase':(scan,dot,3),'expect_nmi_after_pc':pc})
                found.add(pc)
            if cpu.pc==0x7000:break
        assert found=={first_pla,first_pla+1}
    return rows
