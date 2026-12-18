"""Original per-level hidden-item placements and six mutable item plane bases."""
import json
from room_assets import extract_room_data


def extract_world_data(rom):
    def byte(address): return rom.prg[address-0x8000]
    def word(address): return byte(address) | byte(address+1) << 8
    rooms = json.loads(extract_room_data(rom)[0]["rooms/metadata.json"])
    planes = [word(0xddf3+2*i) for i in range(6)]
    assert planes == [0x6cd,0x63d,0x5f5,0x685,0x5ad,0x715]
    assert sorted(planes) == list(range(0x5ad,0x75d,72))
    starts = sorted({word(0x846c+2*i) for i in range(8)})
    assert starts == list(range(0x847c,0x84ec,14))
    levels = []
    for level in range(8):
        pointer = word(0x846c+2*level)
        active = {c['index']:c for c in rooms['levels'][level]['active_cells']}
        placements = []
        for i in range(7):
            room, slot, item = byte(pointer+2*i),byte(pointer+2*i+1),byte(0x84ec+i)
            assert room in active and slot < 6
            assert active[room]['layout_flags'] & 1 << slot, "Hidden item in nonexistent room object"
            placements.append({'room':room,'slot':slot,'item':item,'state_address':planes[slot]+room})
        assert len({p['state_address'] for p in placements}) == 7
        levels.append({'level':level,'source':pointer,'placements':placements})
    ranges = {'placement-pointers.bin':(0x846c,0x847c),'placement-records.bin':(0x847c,0x84ec),
              'placement-items.bin':(0x84ec,0x84f3),'item-plane-pointers.bin':(0xddf3,0xddff),
              'inventory-masks.bin':(0xded8,0xdede)}
    files = {'world/'+name:rom.prg[start-0x8000:end-0x8000] for name,(start,end) in ranges.items()}
    metadata = {'source_ranges':{n:{'start':s,'end_exclusive':e} for n,(s,e) in ranges.items()},
                'item_plane_bases':planes,'levels':levels,'drop_slot_priority':[4,1,3,2,0,5]}
    files['world/metadata.json'] = (json.dumps(metadata,indent=2)+'\n').encode()
    return files, {'levels':8,'placements_per_level':7,'item_planes':6,'item_plane_bytes':72}
